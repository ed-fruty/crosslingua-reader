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
#include <cstring>
#include <iterator>
#include <new>

#include "Epub.h"
#include "Epub/Page.h"
#include "Epub/VisibleTextUtils.h"
#include "Epub/converters/ImageDecoderFactory.h"
#include "Epub/converters/ImageDimsProbe.h"
#include "Epub/converters/ImageToFramebufferDecoder.h"
#include "Epub/htmlEntities.h"
#include "fontIds.h"
#include "modules/lingua/hooks/HyphenationHooks.h"
#include "modules/lingua/services/ParagraphBoundary.h"
#include "modules/lingua/services/TranslatedContentDetector.h"

#pragma GCC diagnostic error "-Wswitch"  // an enum value missing from a table here fails the build

void ChapterHtmlSlimParser::setLingua(const LinguaConfig& config) {
  linguaLayout = config.layout;
  bookPrimaryLang = config.bookPrimaryLang;
  translationFontId = config.translationFontId;
  annotationFontId = config.annotationFontId;
  interlinearPairFn = config.interlinearPairFn;
  wordLensSource = config.wordLensSource;
  linguaTranslatedSidecar = config.translatedSidecar;
}

void ChapterHtmlSlimParser::claimParagraphIndex(const bool isTranslated) {
  currentBlockIsTranslated = isTranslated;
  if (isTranslated) {
    currentBlockParagraphIdx = static_cast<int16_t>(paragraphCounter - 1);
  } else if (!currentBlockIndexAssigned) {
    currentBlockParagraphIdx = paragraphCounter;
    paragraphCounter++;
    currentBlockIndexAssigned = true;
  }
}

bool ChapterHtmlSlimParser::linguaDropsWord() {
  // A <br>-opened block carries no language of its own; its first word settles it.
  classifyBrOpenedBlock();
  if (!wordIsFiltered()) return false;
  if (partWordBufferIndex > 0) {
    linguaFilteredWords++;
    currentBlockDroppedWord = true;
  }
  partWordBufferIndex = 0;
  nextWordContinues = false;  // the next word must not attach to a dropped one
  return true;
}

// Lingua: settle the translation state and paragraph index of a block that was opened by <br>.
//
// A <br/> carries no lang= attribute, so startElement's block-open stamping has nothing to classify
// the block it creates by -- and Calibre's translation plugin emits exactly that shape:
//
//   <p>Original sentence.<br/><span lang="uk">Translated sentence.</span></p>
//
// The <span> opens AFTER the break, so the block's language only becomes knowable once its first
// word arrives. flushPartWordBuffer calls this on every word; everything but the first word of a
// <br>-opened block falls out on the guard below.
//
// The stamping goes through claimParagraphIndex, the single owner of the paragraph-index rule, so
// this context cannot drift from the others. Runs before the word-drop filter, so the block is
// classified even under a layout that drops its words.
void ChapterHtmlSlimParser::classifyBrOpenedBlock() {
  // Only the FIRST word of a still-empty <br>-opened block: partWordBufferIndex > 0 means a real
  // word is about to land (an empty flush must not consume a paragraph index), and isEmpty() stops
  // the second and later words of the same block from re-stamping it.
  if (partWordBufferIndex == 0 || !currentTextBlock || !currentTextBlock->isEmpty()) return;
  if (!currentBlockOpenedByBr) return;
  currentBlockOpenedByBr = false;

  claimParagraphIndex(linguaInTranslatedText());
}

// Lingua: layout-based block filtering, shared by flushPartWordBuffer and the ruby
// handlers. Both, SideBySide and Interlinear emit everything (SideBySide pairs the two languages into
// columns instead of dropping either; Interlinear needs the translated block to become a ParsedText
// so renderInterlinear can read its words for the annotation rows -- it is never laid out as a
// paragraph of its own); OriginalOnly drops translated text -- which is also what the Page
// Translation and Tooltip display modes need, since they surface translations through a popup at view time and
// emitting them inline would double the text and break the tooltip's underline/sentence-index math.
bool ChapterHtmlSlimParser::wordIsFiltered() const { return linguaFilters(linguaInTranslatedText()); }

bool ChapterHtmlSlimParser::linguaFilters(const bool inTranslatedBlock) const {
  switch (linguaLayout) {
    case LinguaLayout::OriginalOnly:
    case LinguaLayout::WordLens:
      return inTranslatedBlock;
    case LinguaLayout::TranslationOnly:
      return !inTranslatedBlock;
    case LinguaLayout::Both:
    case LinguaLayout::SideBySide:
    case LinguaLayout::Interlinear:
      return false;
  }
  return false;  // unreachable: every enumerator returns above
}

// Lingua: which role the lines of the block currently being laid out carry. Only one
// layout puts translated text in the main flow as a SECOND type size, so only one can tag a line:
//
//   Both           the two languages flow inline; a distinct translation font makes the translated
//                  blocks visibly secondary. This is the Interleaved size's only layout. (Normal
//                  shares this layout and must stay body-size, which is why the app hands a 0
//                  translation font for every mode but Interleaved -- the layout engine cannot tell
//                  the two modes apart, and must not try to.)
//   OriginalOnly   translated words never reach a line at all (wordIsFiltered drops them), so there
//                  is nothing to tag; the two overlay modes that map here composite their own,
//                  separately-sized text over the finished page.
//   TranslationOnly  the translation IS the page's primary text -- shrinking it would shrink the
//                  whole chapter, so it stays Body.
//   SideBySide     both columns are the same face by design (a shrunken column would defeat the
//                  pairing), so nothing that reaches THIS function is tagged. The paired path does
//                  tag its translation column LineFontRole::Translation, but for COLOUR, not for a
//                  font — the translation slot is 0 under this mode, so the role resolves back to
//                  the body font (see renderSideBySide). Two paths reach here under SideBySide and
//                  both are main-flow text, hence Body: the soft-flush escape, and the full-width
//                  fallback makePagesTableMode takes for a translation with no original to pair
//                  with. KNOWN GAP, benign: translated text arriving either way is outside the
//                  Translation Colour row's reach and draws black like the source. Black is the
//                  row's own default, so it is never a colour the user did not pick; tagging these
//                  Translation would close it (the font resolves to Body either way) at the cost of
//                  making a rare fallback path carry a role its comment says it must not.
//   Interlinear    the translated text does NOT flow inline at all: renderInterlinear re-emits it
//                  into its own small rows tagged LineFontRole::Annotation, which resolve through the
//                  annotation slot instead. Source lines therefore stay Body. The translated block
//                  normally never reaches here — it is consumed by the pairing, not flushed through
//                  makePages — with ONE exception: characterData's soft flush is a mid-block escape
//                  that bypasses the pairing, and it answers Body for a translated block, i.e. the
//                  translation at full body size in the main flow. That is why the soft flush holds
//                  a paired layout to the base ceiling and treats a flush there as an OOM backstop
//                  rather than a routine chunking step (see the threshold comment there).
//
// Reads the block-level translated flag, not the per-word one wordIsFiltered() uses: a
// role applies to a whole laid-out line, and currentBlockIsTranslated is exactly the granularity of
// the block that is being flushed (see the makePagesTableMode comment for why it is still valid
// here).
LineFontRole ChapterHtmlSlimParser::currentLineRole() const {
  // No distinct translation font configured: every line is Body, i.e. exactly the pre-existing
  // layout, and fontIdForRole would resolve Translation back to fontId anyway.
  if (translationFontId == 0 || !currentBlockIsTranslated) return LineFontRole::Body;
  switch (linguaLayout) {
    case LinguaLayout::Both:
      return LineFontRole::Translation;
    case LinguaLayout::OriginalOnly:
    case LinguaLayout::TranslationOnly:
    case LinguaLayout::SideBySide:
    case LinguaLayout::Interlinear:
    case LinguaLayout::WordLens:
      break;
  }
  return LineFontRole::Body;
}

// Stamp a main-flow line (addLineToPage) with its originating paragraph index, so the renderer and
// the Page Translation overlay can map rendered lines back to original paragraphs, and with the
// role it was measured and advanced with, which is the whole of what the renderer needs to draw it
// in the same font (PageLine::render -> PageFontSet::forRole). The pitch addLineToPage advances by
// comes from the same role: yPos is the top of the line box and TextBlock::render puts the baseline
// at yPos + rubyShift + ascender(drawing font), so advancing by the line's own advanceY tiles boxes
// of different type sizes edge to edge.
void ChapterHtmlSlimParser::stampLinguaLine(PageLine& line) {
  line.paragraphIdx = currentBlockParagraphIdx;
  line.fontRole = layoutLineRole;
  // Track which original paragraph indices contribute to this page. Translated blocks share their
  // original's index (via the pairing logic in startElement), so the range still represents original
  // paragraphs.
  if (currentBlockParagraphIdx >= 0) {
    if (currentPage->firstParagraphIdx < 0) {
      currentPage->firstParagraphIdx = currentBlockParagraphIdx;
    }
    currentPage->lastParagraphIdx = currentBlockParagraphIdx;
  }
}

namespace {
bool carriesBlockLanguage(const char* name) {
  static constexpr const char* IGNORED[] = {"html", "body", "table", "tr", "td", "th"};
  return std::none_of(std::begin(IGNORED), std::end(IGNORED),
                      [name](const char* tag) { return strcmp(name, tag) == 0; });
}
}  // namespace

// ── Translated and inserted elements ────────────────────────────────────────────────────────────────

// Called by startElement right after its non-visible bookkeeping and before its skip check.
//
// A lang= that differs from the book's own marks translated text. The comparison is the one Section's
// "does this chapter have a translation" check uses, so the two cannot disagree. A document-level
// lang (html, body) and table tags do not count.
//
// An element TranslationHtmlRewriter inserted holds no original text: make it non-visible for offset
// counting (endElement unwinds it like any other non-visible element), and pre-cancel the XPath
// paragraph / list-item increment startElement is about to apply -- unless the element sits in a
// skipped subtree, where startElement returns before incrementing (the counters are unsigned, so
// the pre-decrement of a zero count wraps back on the increment).
void ChapterHtmlSlimParser::linguaOnElementStart(const char* name, const char** atts) {
  if (linguaTranslatedDepth >= 0 && depth <= linguaTranslatedDepth) linguaTranslatedDepth = -1;  // left it
  if (linguaInsertedDepth >= 0 && depth <= linguaInsertedDepth) linguaInsertedDepth = -1;
  if (atts == nullptr) return;
  const char* lang = nullptr;
  const char* inserted = nullptr;
  for (int i = 0; atts[i]; i += 2) {
    if (strcmp(atts[i], "lang") == 0 || strcmp(atts[i], "xml:lang") == 0) lang = atts[i + 1];
    // Only OUR sidecar's blocks: a book's own XHTML is counted exactly as KOReader counts it.
    if (linguaTranslatedSidecar && strcmp(atts[i], lingua::content::INSERTED_TRANSLATION_ATTR) == 0) {
      inserted = atts[i + 1];
    }
  }
  if (lang != nullptr && carriesBlockLanguage(name) &&
      lingua::content::isTranslatedLangTag(lang, bookPrimaryLang.c_str())) {
    // The text before the element belongs to the other language.
    if (partWordBufferIndex > 0 && skipUntilDepth >= depth) {
      flushPartWordBuffer();
      nextWordContinues = true;
    }
    if (linguaTranslatedDepth < 0) linguaTranslatedDepth = depth;
    if (linguaHyphenation::translatedLanguage != lang) linguaHyphenation::translatedLanguage = lang;
    if (linguaFilters(true)) dropCap.firstLetterPending = false;
  }
  if (inserted == nullptr || strcmp(inserted, "true") != 0) return;
  if (linguaInsertedDepth < 0) linguaInsertedDepth = depth;
  if (visibleTextScope.counts()) visibleTextScope.enterElement("head");  // any non-visible element
  if (skipUntilDepth < depth) return;
  if (strcmp(name, "p") == 0) xpathParagraphIndex--;
  if (strcmp(name, "li") == 0) xpathListItemIndex--;
}

void ChapterHtmlSlimParser::linguaOnElementEnd() {
  // Closing the translated element (depth still counts it): its last word ends here.
  if (linguaTranslatedDepth != depth - 1 || partWordBufferIndex == 0 || skipUntilDepth < depth) return;
  flushPartWordBuffer();
  nextWordContinues = true;
}

void ChapterHtmlSlimParser::linguaPrepareBlockMarker(const char* name) {
  if (!currentTextBlock) return;
  const bool translated = linguaElementTranslated();
  // This element is (or sits inside) an inserted block: depth has not been incremented for it yet.
  const bool inserted = linguaInsertedDepth >= 0 && depth >= linguaInsertedDepth;
  // An inserted <li> is not an item of the original list: it repeats its original's number instead
  // of taking the next one (startElement increments the counter right after this).
  if (inserted && strcmp(name, "li") == 0 && !listStack.empty() && listStack.back().ordered) {
    listStack.back().counter -= 1;
  }
  if (translated && linguaFilters(true)) {
    currentTextBlock->setLinguaDropInput();
    return;
  }
  // Also clears a drop latched on an empty block that this one now reuses. flushPartWordBuffer sets
  // (and clears) the flags for every word that follows.
  currentTextBlock->setLinguaTranslatedInput(translated, inserted);
}
