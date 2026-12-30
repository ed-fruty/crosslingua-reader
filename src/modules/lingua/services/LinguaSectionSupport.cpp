#include <Epub/Section.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>

#include "Epub/Page.h"
#include "Epub/parsers/ChapterHtmlSlimParser.h"
#include "modules/lingua/hooks/HyphenationHooks.h"
#include "modules/lingua/services/LinguaCacheKey.h"
#include "modules/lingua/services/TranslatedContentDetector.h"

namespace {
// Format of everything Lingua adds to a section file: its header block, the PageLine and Page fields,
// and how the Lingua layouts lay pages out. Upstream's SECTION_FILE_VERSION covers the rest and is never
// touched by the fork. Any change here rebuilds every cached chapter.
constexpr uint8_t LINGUA_SECTION_FORMAT = 1;
}  // namespace

std::string Section::getTranslatedHtmlPath() const {
  return epub->getCachePath() + "/sections/" + std::to_string(spineIndex) + ".translated.html";
}

std::string Section::getTranslationPairCachePath() const {
  return epub->getCachePath() + "/sections/" + std::to_string(spineIndex) + ".pairs";
}

std::string Section::getTranslationSourcePath() const {
  // The file that actually CONTAINS this chapter's translation. A reader-translated chapter has a
  // committed sidecar; a plugin-translated (Calibre) book has none and carries its translation inside
  // the chapter's own XHTML. The overlays used to be handed the sidecar path unconditionally, so on
  // an embedded-translation book they opened nothing and silently showed no translations at all.
  return hasTranslatedSidecar() ? getTranslatedHtmlPath() : getCachedHtmlPath();
}

std::string Section::getCachedHtmlPath() const {
  return epub->getCachePath() + "/html/" + std::to_string(spineIndex) + ".html";
}

bool Section::hasTranslatedSidecar() const {
  // The translated HTML is committed atomically: it is written to a ".part" file and only
  // renamed into place after a clean, complete write. So a finished translation is exactly
  // "the final file exists" — a power loss mid-translation leaves only a ".part", never a
  // truncated final file. This also keeps pre-existing translated caches (written before the
  // atomic-commit change) valid, so users are never forced to re-translate. The stale ".part"
  // itself is reclaimed by clearCache() on the next .bin invalidation.
  return Storage.exists(getTranslatedHtmlPath().c_str());
}

bool Section::hasTranslation() const {
  if (translationPresence_ != TranslationPresence::Unknown) {
    return translationPresence_ == TranslationPresence::Yes;
  }
  // A committed sidecar IS a translation by construction; no scan needed, and this keeps the
  // reader-translated path at exactly the single SD stat it always cost.
  if (hasTranslatedSidecar()) {
    translationPresence_ = TranslationPresence::Yes;
    return true;
  }
  // No sidecar: the translation, if any, is embedded in the chapter's own XHTML. That needs the
  // unzipped HTML, which is cached per book and outlives every .bin invalidation -- so any chapter
  // that has ever been built answers from disk here.
  const std::string htmlPath = getCachedHtmlPath();
  if (Storage.exists(htmlPath.c_str())) {
    bool textless = false;
    const bool translated = lingua::content::htmlHasTranslatedBlock(htmlPath, epub->getLanguage(), &textless);
    translationPresence_ = translated ? TranslationPresence::Yes : TranslationPresence::No;
    textPresence_ = textless ? TextPresence::Textless : TextPresence::HasText;
    return translated;
  }
  // Not knowable without inflating the spine, which is not this function's call to make. Stay
  // Unknown (so the next call re-resolves) and answer in the safe direction -- see SectionMembers.inc.
  return true;
}

void Section::resolveTranslationPresence() {
  if (translationPresence_ != TranslationPresence::Unknown) return;
  // Try the free routes first (sidecar stat, or a scan of an already-unzipped chapter HTML). NOT
  // via its return value: hasTranslation() answers true while Unknown, so only the memo says
  // whether it actually resolved anything.
  (void)hasTranslation();
  if (translationPresence_ != TranslationPresence::Unknown) return;
  // Only reachable with no sidecar and no cached chapter HTML. Inflate it -- the same inflate a
  // build of this chapter pays, promoted to the same cache startBuild() then reuses, so this
  // hoists the cost rather than adding one.
  std::string parsePath;
  bool promoted = false;
  if (!ensureChapterHtml(parsePath, promoted)) {
    LOG_DBG("SCT", "Could not inflate spine %d to resolve translation presence", spineIndex);
    return;  // stays Unknown -> hasTranslation() keeps answering in the safe direction
  }
  bool textless = false;
  translationPresence_ = lingua::content::htmlHasTranslatedBlock(parsePath, epub->getLanguage(), &textless)
                             ? TranslationPresence::Yes
                             : TranslationPresence::No;
  textPresence_ = textless ? TextPresence::Textless : TextPresence::HasText;
  if (!promoted) {
    // An un-promoted temp is nobody's to keep: startBuild() would re-inflate it under its own
    // ownership rules, and leaving it would strand a stale ".tmp_<n>.html" in the cache dir.
    Storage.remove(parsePath.c_str());
  }
}

std::string Section::linguaBookLanguage() const { return epub->getLanguage(); }

bool Section::isTextless() const {
  // Both scan sites record textPresence_, so a caller that has already resolved translation
  // presence -- which every caller does, the fallback gate included -- answers from memory here.
  // Unknown means no scan has run (or the inflate failed): answer false, the safe direction.
  return textPresence_ == TextPresence::Textless;
}

LinguaLayout Section::effectiveLayout(const LinguaLayout requested, const bool translatedSource) {
  // With no translation in the source there are no translated words to drop, keep or pair, so EVERY
  // layout degrades to Both -- which on an untranslated chapter is just the plain original. Both is
  // therefore both the request and the fallback, which is exactly why it says nothing about the
  // source the pages came from and why the caller pairs this with the translatedSource flag in the
  // cache key. See the declaration comment in SectionMembers.inc.
  //
  // Word Lens is the exception: its glosses come from a language-pair pack, not from a translation,
  // so an untranslated chapter is exactly what it is for. With a translation present it still drops
  // the translated words (wordIsFiltered), so the layout never needs the downgrade.
  if (requested == LinguaLayout::WordLens) return requested;
  return translatedSource ? requested : LinguaLayout::Both;
}

bool Section::ensureChapterHtml(std::string& outParsePath, bool& outPromoted) {
  const auto htmlDir = epub->getCachePath() + "/html";
  const auto htmlPath = getCachedHtmlPath();
  const auto tmpHtmlPath = htmlDir + "/.tmp_" + std::to_string(spineIndex) + ".html";

  if (Storage.exists(htmlPath.c_str())) {
    LOG_DBG("SCT", "Reusing cached HTML %s", htmlPath.c_str());
    outParsePath = htmlPath;
    outPromoted = true;
    return true;
  }

  Storage.mkdir(htmlDir.c_str());

  // Retry logic for SD card timing issues
  bool streamed = false;
  uint32_t fileSize = 0;
  for (int attempt = 0; attempt < 3 && !streamed; attempt++) {
    if (attempt > 0) {
      LOG_DBG("SCT", "Retrying stream (attempt %d)...", attempt + 1);
      delay(50);  // Brief delay before retry
    }

    // Remove any incomplete file from previous attempt before retrying
    if (Storage.exists(tmpHtmlPath.c_str())) {
      Storage.remove(tmpHtmlPath.c_str());
    }

    HalFile tmpHtml;
    if (!Storage.openFileForWrite("SCT", tmpHtmlPath, tmpHtml)) {
      continue;
    }
    // Larger chunks mean far fewer SD writes inflating the HTML; a 1KB chunk turned a 584KB
    // single-spine novel into ~570 tiny writes (multi-second). 8KB keeps the transient buffers
    // small while cutting the write count 8x.
    streamed = epub->readItemContentsToStream(epub->getSpineItem(spineIndex).href, tmpHtml, 8192);
    fileSize = tmpHtml.size();
    // Explicitly close() file before calling Storage.remove()
    tmpHtml.close();

    // If streaming failed, remove the incomplete file immediately
    if (!streamed && Storage.exists(tmpHtmlPath.c_str())) {
      Storage.remove(tmpHtmlPath.c_str());
      LOG_DBG("SCT", "Removed incomplete temp file after failed attempt");
    }
  }

  if (!streamed) {
    LOG_ERR("SCT", "Failed to stream item contents to temp file after retries");
    return false;
  }

  LOG_DBG("SCT", "Streamed temp HTML to %s (%d bytes)", tmpHtmlPath.c_str(), fileSize);

  // Promote to the persistent HTML cache immediately -- the inflate is complete and the bytes are
  // valid regardless of whether the layout build finishes, so reopening (even a window-only spine
  // that never finalizes its .bin) skips re-inflation. If the rename fails we just parse the temp.
  if (Storage.rename(tmpHtmlPath.c_str(), htmlPath.c_str())) {
    outParsePath = htmlPath;
    outPromoted = true;
  } else {
    LOG_DBG("SCT", "Failed to promote HTML cache; parsing from temp");
    outParsePath = tmpHtmlPath;
    outPromoted = false;
  }
  return true;
}

void Section::linguaWriteHeader(const ReaderRenderSpec& spec, const std::string& chapterHtmlPath) {
  // Lay out from the sidecar only when it exists as a complete, committed file. This is "which file do
  // I parse", not "does this chapter have a translation": a plugin-translated chapter has no sidecar.
  linguaBuildsFromSidecar_ = hasTranslatedSidecar();
  // For a plugin-translated book the answer lives INSIDE the chapter HTML, so it is resolved only now,
  // when that file is known to exist. `embedded` false also means "this build did not look".
  bool translatedSource = true;  // a committed sidecar is bilingual by construction
  bool embedded = false;
  if (!linguaBuildsFromSidecar_) {
    if (translationPresence_ == TranslationPresence::Unknown) {
      translationPresence_ = lingua::content::htmlHasTranslatedBlock(chapterHtmlPath, epub->getLanguage())
                                 ? TranslationPresence::Yes
                                 : TranslationPresence::No;
    }
    embedded = translatedSource = translationPresence_ == TranslationPresence::Yes;
  }

  // The header and the parser both use the effective (post-fallback) layout and the normalized fonts,
  // and linguaHeaderMatches() normalizes the lookup the same way.
  linguaBuildSpec_ = spec.lingua;
  linguaBuildSpec_.layout = effectiveLayout(spec.lingua.layout, translatedSource);
  if (linguaBuildSpec_.layout != spec.lingua.layout) {
    LOG_DBG("SCT", "No translation for spine %d; laying out with the Both layout", spineIndex);
  }
  linguaBuildSpec_.translationFontId =
      lingua::keyedTranslationFontId(spec.lingua.translationFontId, linguaBuildSpec_.layout);
  linguaBuildSpec_.annotationFontId =
      lingua::keyedAnnotationFontId(spec.lingua.annotationFontId, linguaBuildSpec_.layout);
  linguaBuildSpec_.wordLensKey = lingua::keyedWordLensKey(spec.lingua.wordLensKey, linguaBuildSpec_.layout);

  if (!file) return;
  serialization::writePod(file, LINGUA_SECTION_FORMAT);
  serialization::writePod(file, linguaBuildSpec_.translationFontId);
  serialization::writePod(file, linguaBuildSpec_.annotationFontId);
  serialization::writePod(file, linguaBuildSpec_.wordLensKey);
  serialization::writePod(file, static_cast<uint8_t>(linguaBuildSpec_.layout));
  // Whether the source contained translations. The layout cannot express it: Both is stamped both by an
  // untranslated chapter and by one that simply requested Normal.
  serialization::writePod(file, translatedSource);
  // Not a cache key: "the chapter's own XHTML embeds translations" never changes for a book file, so a
  // load answers `sidecar exists || embedded` with one SD stat instead of scanning the chapter.
  serialization::writePod(file, embedded);
}

void Section::linguaRedirectParse(std::string& parsePath) const {
  if (!linguaBuildsFromSidecar_) return;
  parsePath = getTranslatedHtmlPath();
  LOG_DBG("SCT", "Using translated HTML: %s", parsePath.c_str());
}

void Section::linguaConfigureParser(ChapterHtmlSlimParser& parser) const {
  parser.setLingua({linguaBuildSpec_.layout, epub->getLanguage(), linguaBuildSpec_.translationFontId,
                    linguaBuildSpec_.annotationFontId, linguaBuildSpec_.interlinearPairFn,
                    linguaBuildSpec_.wordLensKey != 0 ? linguaBuildSpec_.wordLensSource : nullptr,
                    linguaBuildsFromSidecar_});
  // The parser sets it again from each translated block, so it never leaks across books.
  linguaHyphenation::translatedLanguage.clear();
}

void Section::linguaClearPartials() const {
  for (const std::string& path : {getTranslatedHtmlPath(), getTranslationPairCachePath()}) {
    const std::string part = path + ".part";
    if (Storage.exists(part.c_str())) Storage.remove(part.c_str());
  }
}

bool Section::linguaHeaderMatches(const ReaderRenderSpec& spec, const uint32_t offset) {
  const auto resumeAt = file.position();
  file.seek(offset);
  uint8_t fileFormat;
  int fileTranslationFontId;
  int fileAnnotationFontId;
  uint32_t fileWordLensKey;
  uint8_t fileLinguaLayout;
  bool fileTranslatedSource;
  bool fileEmbeddedTranslation;
  serialization::readPod(file, fileFormat);
  serialization::readPod(file, fileTranslationFontId);
  serialization::readPod(file, fileAnnotationFontId);
  serialization::readPod(file, fileWordLensKey);
  serialization::readPod(file, fileLinguaLayout);
  serialization::readPod(file, fileTranslatedSource);
  serialization::readPod(file, fileEmbeddedTranslation);

  // Match on the EFFECTIVE (post-fallback) layout: an untranslated chapter is laid out and its
  // header stamped with the Both layout by startBuild(), so it must also be looked up under Both
  // -- otherwise a filtering layout never matches the Both-stamped cache and rebuilds on every
  // visit. See effectiveLayout().
  //
  // The source flag is the other half of the Lingua key. Both is stamped by an
  // untranslated chapter AND by a chapter that simply requested Normal, so without this compare a
  // chapter laid out before its translation was downloaded would stay a cache HIT afterwards and
  // serve untranslated pages in a bilingual mode (and, symmetrically, a translated cache would
  // survive the translation being deleted). Resolved once per Section (memoized inside
  // hasTranslation()) and shared with the layout resolution below.
  // Recomputed from the two independent halves rather than by re-scanning the chapter HTML: the
  // embedded half is immutable for a given book file, so the previous build's memo is still valid,
  // and the sidecar half is one SD stat. That keeps every chapter load -- Normal mode included --
  // at the single stat this check has always cost.
  const bool hasSidecar = hasTranslatedSidecar();
  const bool translatedSource = hasSidecar || fileEmbeddedTranslation;
  // ...but only ADOPT it as the memoized answer when it is exact. A build that read the sidecar
  // never looked at the chapter HTML, so it stamped embedded=false without knowing -- recognisable
  // as "translatedSource stamped true while embedded stamped false". If that sidecar has since been
  // deleted, `translatedSource` above understates the truth. It still forces the right outcome (a
  // key MISS, hence a rebuild -- which is required anyway, the source file changed), but it must
  // NOT be memoized, or the rebuild would trust it instead of scanning and would stamp a plugin-
  // translated chapter as untranslated.
  const bool embeddedIsKnown = fileEmbeddedTranslation || !fileTranslatedSource;
  if (hasSidecar || embeddedIsKnown) {
    translationPresence_ = translatedSource ? TranslationPresence::Yes : TranslationPresence::No;
  }
  const LinguaLayout layout = effectiveLayout(spec.lingua.layout, translatedSource);
  const bool matches = fileFormat == LINGUA_SECTION_FORMAT &&
                       lingua::keyedTranslationFontId(spec.lingua.translationFontId, layout) == fileTranslationFontId &&
                       lingua::keyedAnnotationFontId(spec.lingua.annotationFontId, layout) == fileAnnotationFontId &&
                       lingua::keyedWordLensKey(spec.lingua.wordLensKey, layout) == fileWordLensKey &&
                       translatedSource == fileTranslatedSource && static_cast<uint8_t>(layout) == fileLinguaLayout;
  file.seek(resumeAt);
  if (matches) return true;
  file.close();
  LOG_ERR("SCT", "Deserialization failed: Lingua parameters do not match");
  clearCache();
  return false;
}

bool Section::linguaPageForVisibleTextOffset(const uint32_t offset, std::optional<uint16_t>& out) const {
  const int hint = linguaTieBreakPage_;
  linguaTieBreakPage_ = -1;
  // Only a caller's saved page can say which of several tied pages it meant, and only a translated
  // sidecar has text that adds no offset. Anything else keeps upstream's answer unchanged. A
  // committed sidecar replaces the chapter's .bin, so "sidecar exists" is "these pages came from it".
  if (hint < 0 || !hasTranslatedSidecar()) return false;
  const auto hintStart = getVisibleTextOffsetForPage(static_cast<uint16_t>(hint));
  if (!hintStart || *hintStart != offset) return false;  // the hint is not one of the tied pages
  out = static_cast<uint16_t>(hint);
  return true;
}
