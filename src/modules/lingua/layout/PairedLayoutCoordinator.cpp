#include <Epub/parsers/ChapterHtmlSlimParser.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Utf8.h>
#include <XmlParserUtils.h>
#include <expat.h>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <new>

#include "Epub.h"
#include "Epub/Page.h"
#include "Epub/VisibleTextUtils.h"
#include "Epub/converters/ImageDecoderFactory.h"
#include "Epub/converters/ImageDimsProbe.h"
#include "Epub/converters/ImageToFramebufferDecoder.h"
#include "Epub/htmlEntities.h"
#include "Epub/hyphenation/Hyphenator.h"
#include "fontIds.h"
#include "modules/lingua/services/ParagraphBoundary.h"
#include "modules/lingua/services/TranslatedContentDetector.h"
void ChapterHtmlSlimParser::flushBufferedOriginal() {
  if (!bufferedOriginalBlock) return;

  // Swap the buffered original into currentTextBlock so makePages() lays it out, and point the
  // block-level paragraph state at the buffered original so both the marker guard and the emitted
  // PageLines' paragraphIdx match it. Save/restore the caller's in-flight state around the swap.
  auto savedBlock = std::move(currentTextBlock);
  const int16_t savedParagraphIdx = currentBlockParagraphIdx;
  const bool savedIsTranslated = currentBlockIsTranslated;
  // The in-flight block's inline size; the buffered block is laid out at its own.
  const InlineSizeState savedInlineSize = inlineSize;
  // The footnotes of the block being parsed must not be delivered with this one.
  FootnoteLedger parkedFootnotes = adoptBufferedFootnoteLedger();

  currentTextBlock = std::move(bufferedOriginalBlock);
  currentBlockParagraphIdx = bufferedOriginalParagraphIdx;
  currentBlockIsTranslated = false;
  inlineSize = bufferedOriginalInlineSize;

  // A translation too long to pair still follows this block, so it is not marked as untranslated.
  const bool translationFollows = savedIsTranslated && savedBlock && !savedBlock->isEmpty();
  if (!translationFollows) appendSideBySideNoTranslationMarkerIfUnpaired();
  // A break requested since this block was buffered belongs after it.
  const bool breakAfter = pendingPageBreak;
  pendingPageBreak = false;
  makePages();
  pendingPageBreak = breakAfter;

  releaseFootnoteLedger(parkedFootnotes);
  currentTextBlock = std::move(savedBlock);
  currentBlockParagraphIdx = savedParagraphIdx;
  currentBlockIsTranslated = savedIsTranslated;
  inlineSize = savedInlineSize;
}

// Lingua (SideBySide, mode 5): lay a SOURCE block and its paired TRANSLATION block into
// two half-width columns, emitted as lockstep PageLine rows sharing one yPos and advancing one
// lineHeight per row. Both columns stamp the original paragraph's index
// (bufferedOriginalParagraphIdx) so the Page Translation overlay's line->paragraph mapping still
// resolves. RTL is handled per-word inside each half-width line by layoutAndExtractLines.
//
// SOURCE vs LEFT: today the source is the physically left column and the translation the right one,
// but the two are NOT the same thing and the code below never treats them as such. Everything
// keyed to the content — the footnote drain, the block style, the paragraph index — follows the
// SOURCE stream by name; only sourceColX / transColX are physical. A future column-order setting
// then only has to swap those two x values.

void ChapterHtmlSlimParser::flushPendingFootnotesToCurrentPage() {
  if (pendingFootnotes.empty()) return;
  if (currentPage) {
    for (const auto& pending : pendingFootnotes) {
      currentPage->addFootnote(pending.entry.number, pending.entry.href, static_cast<int16_t>(currentPageNextY - 1));
    }
  }
  // Cleared either way: an entry left here would be delivered with the next block.
  pendingFootnotes.clear();
}

void ChapterHtmlSlimParser::placeSourceLinks(TextBlock& line, const int16_t xOffset, const int16_t yPos,
                                             const int lineHeight) {
  for (const auto& link : line.takeLinkSpans()) {
    if (insideFootnoteLink && !currentReferencePlaced && link.reference == currentReference &&
        currentFootnote.number[0] != '\0') {
      pendingFootnotes.push_back({currentFootnote, currentReference});
      currentReferencePlaced = true;
    }
    const auto footnote =
        std::find_if(pendingFootnotes.begin(), pendingFootnotes.end(),
                     [&link](const PendingFootnote& pending) { return pending.reference == link.reference; });
    if (footnote != pendingFootnotes.end()) {
      for (auto it = pendingFootnotes.begin(); it <= footnote; ++it) {
        currentPage->addFootnote(it->entry.number, it->entry.href, yPos, it->reference);
      }
      pendingFootnotes.erase(pendingFootnotes.begin(), footnote + 1);
    }
    if (!currentPage->addLink(link.href, static_cast<int16_t>(xOffset + link.x),
                              static_cast<int16_t>(yPos - link.topLift), link.width,
                              static_cast<int16_t>(lineHeight + link.topLift))) {
      LOG_DBG("EHP", "Dropped page link: %.48s", link.href);
    }
  }
}

int ChapterHtmlSlimParser::lineOverhang(const int lineFontId) const {
  return std::max(0, renderer.getLineHeight(lineFontId) - renderer.getLineHeight(lineFontId, lineCompression));
}

void ChapterHtmlSlimParser::applyBufferedPageBreak(ParsedText& block) {
  BlockStyle& style = block.getBlockStyle();
  if (!style.pageBreakBefore) return;
  style.pageBreakBefore = false;
  if (currentPage && !currentPage->elements.empty()) completeCurrentPage();
}

ChapterHtmlSlimParser::FootnoteLedger ChapterHtmlSlimParser::adoptBufferedFootnoteLedger() {
  FootnoteLedger parked;
  parked.wordBase = wordsExtractedInBlock;
  // Swaps, never copies: an entry lives in exactly one ledger at every instant, so nothing can be
  // delivered twice or lost in transit. Both swaps are O(1) and recycle the two buffers between the
  // ledgers instead of allocating, so a chapter of footnoted paragraphs allocates once.
  parked.pending.swap(pendingFootnotes);
  pendingFootnotes.swap(bufferedOriginalFootnotes);
  wordsExtractedInBlock = bufferedOriginalWordsExtracted;
  return parked;
}

void ChapterHtmlSlimParser::releaseFootnoteLedger(FootnoteLedger& parked) {
  // Anything still pending belongs to the buffered block and had no line of its own to land on (its
  // layout produced fewer lines than its anchors need, or bailed out before emitting any), so give it
  // the same best-effort page the end-of-block net gives every such entry rather than letting it cross
  // into the in-flight block's ledger. Normally a no-op: makePages and both custom emitters run that
  // net themselves before returning.
  flushPendingFootnotesToCurrentPage();
  bufferedOriginalFootnotes.swap(pendingFootnotes);
  bufferedOriginalWordsExtracted = 0;
  pendingFootnotes.swap(parked.pending);
  wordsExtractedInBlock = parked.wordBase;
}

void ChapterHtmlSlimParser::linguaMakePages(const bool paragraphEnd) {
  // currentBlockIsTranslated / currentBlockParagraphIdx are stamped AFTER this flush by the caller,
  // so here they still describe the block being flushed -- exactly what the pairing builders inspect.
  if (linguaLayout == LinguaLayout::SideBySide) {
    makePagesTableMode();
  } else if (linguaLayout == LinguaLayout::Interlinear) {
    makePagesInterlinearMode();
  } else {
    makePages(true, paragraphEnd);
  }
}

void ChapterHtmlSlimParser::linguaMakeTrailingPages() {
  // Flush the trailing outermost block through the pairing builder that owns this layout. A trailing
  // original is buffered (not laid out) there, so drain any block still buffered -- the last original
  // of the chapter -- full-width via flushBufferedOriginal (which appends the italic "not translated"
  // marker under SideBySide only; Interlinear just shows the source).
  if (linguaLayout != LinguaLayout::SideBySide && linguaLayout != LinguaLayout::Interlinear) {
    makePages();
    return;
  }
  if (linguaLayout == LinguaLayout::SideBySide) {
    makePagesTableMode();
  } else {
    makePagesInterlinearMode();
  }
  flushBufferedOriginal();
}
