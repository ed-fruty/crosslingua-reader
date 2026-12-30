// Lingua members of CrossPointSettings (hooks/SettingsMembers.inc).
#include <cstring>
#include <iterator>

#include "CrossPointSettings.h"
#include "ReaderFontSizes.h"
#include "fontIds.h"
#include "modules/lingua/activities/LanguagePickerActivity.h"
#include "modules/lingua/modes/LinguaModeRegistry.h"
#include "modules/lingua/modes/interlinear/InterlinearPairing.h"
#include "modules/lingua/wordlens/WordLensService.h"

#pragma GCC diagnostic error "-Wswitch"  // an enum value missing from a table here fails the build

namespace {
uint8_t clamp(const uint8_t value, const uint8_t count, const uint8_t fallback) {
  return value < count ? value : fallback;
}

void copyToField(char* dest, const char* src, const size_t size) {
  strncpy(dest, src, size - 1);
  dest[size - 1] = '\0';
}

int notoSansReaderFontId(const uint8_t pointSize) {
  switch (pointSize) {
    case 12:
      return NOTOSANS_12_FONT_ID;
    case 16:
      return NOTOSANS_16_FONT_ID;
    case 18:
      return NOTOSANS_18_FONT_ID;
    case 14:
    default:
      return NOTOSANS_14_FONT_ID;
  }
}
}  // namespace

int CrossPointSettings::bookGlyphFallbackFontId(const uint8_t pointSize) const {
  const int fontId = getReaderFontId(pointSize);
  for (const uint8_t pt : BUILTIN_READER_POINT_SIZES) {
    if (fontId == edslabReaderFontId(pt)) return notoSansReaderFontId(pt);
  }
  return fontId;
}

int CrossPointSettings::edslabReaderFontId(const uint8_t pointSize) {
  switch (pointSize) {
    case 12:
      return EDSLAB_12_FONT_ID;
    case 16:
      return EDSLAB_16_FONT_ID;
    case 18:
      return EDSLAB_18_FONT_ID;
    case 14:
    default:
      return EDSLAB_14_FONT_ID;
  }
}

void CrossPointSettings::linguaToJson(JsonDocument& doc) const {
  // Upstream writes its only built-in family here; the fork has two.
  doc["fontFamily"] = fontFamily;
  doc["translationLanguage"] = translationLanguage;
  doc["sourceTranslationLanguage"] = sourceTranslationLanguage;
  doc["translationEngine"] = translationEngine;
  doc["translateApiKey"] = translateApiKey;
  doc["translationDisplayMode"] = translationDisplayMode;
  doc["translationShade"] = translationShade;
  // One colour key per mode that owns one; see the LINGUA_SHADE comment for why they are never
  // folded into translationShade.
  doc["interlinearAnnotationShade"] = interlinearAnnotationShade;
  doc["interlinearAnnotationSize"] = interlinearAnnotationSize;
  doc["interlinearToggleByLongPress"] = interlinearToggleByLongPress;
  doc["interlinearToggleButtons"] = interlinearToggleButtons;
  doc["sideBySideTranslationShade"] = sideBySideTranslationShade;
  // One key per mode. These are NEW names, not a rename of the single "translationSize" key they
  // replace: keys are append-only, and a file still carrying the old key must fall through to the
  // per-mode DEFAULTS (that is what preserves the overlays' historical Smaller behaviour) rather
  // than inherit one shared choice. toJson() rebuilds the document from scratch on every save, so
  // the retired key disappears from the file on the next write without a migration step.
  doc["interleavedTranslationSize"] = interleavedTranslationSize;
  doc["tooltipTranslationSize"] = tooltipTranslationSize;
  doc["pageTranslationSize"] = pageTranslationSize;
  doc["tooltipButtons"] = tooltipButtons;
  doc["tooltipBehavior"] = tooltipBehavior;
  doc["pageTranslationButtons"] = pageTranslationButtons;
  doc["wordLensLevel"] = wordLensLevel;
  doc["wordLensPageButtons"] = wordLensPageButtons;
  doc["wordLensNavigation"] = wordLensNavigation;
  doc["wordLensEmptyStrips"] = wordLensEmptyStrips;
  doc["wordLensToggleByLongPress"] = wordLensToggleByLongPress;
  doc["wordLensHint"] = wordLensHint;
}

bool CrossPointSettings::linguaFromJson(JsonVariantConst doc) {
  bool migrated = false;
  // A missing key keeps the default (EdsLab). Index 0 was Noto Serif, which EdsLab replaced; upstream
  // turns it into the SD family of that name, so undo that unless the file names an SD family itself.
  const uint8_t storedFamily = doc["fontFamily"] | (uint8_t)EDSLAB;
  fontFamily = clamp(storedFamily, BUILTIN_FONT_COUNT, EDSLAB);
  const char* sdFamily = doc["sdFontFamilyName"] | "";
  if (storedFamily == LEGACY_NOTOSERIF && sdFamily[0] == '\0') sdFontFamilyName[0] = '\0';

  // Absent keys keep the defaults, so older files load unchanged.
  translationLanguage = doc["translationLanguage"] | translationLanguage;
  sourceTranslationLanguage = doc["sourceTranslationLanguage"] | sourceTranslationLanguage;
  translationEngine = clamp(doc["translationEngine"] | (uint8_t)ENGINE_GOOGLE_V2, (uint8_t)TRANSLATION_ENGINE_COUNT,
                            (uint8_t)ENGINE_GOOGLE_V2);
  copyToField(translateApiKey, doc["translateApiKey"] | "", sizeof(translateApiKey));
  translationShade =
      clamp(doc["translationShade"] | (uint8_t)SHADE_DIMMED, (uint8_t)TRANSLATION_SHADE_COUNT, (uint8_t)SHADE_DIMMED);
  // Absent key (every install that predates the rows) adopts LINGUA_BLACK, which is what both modes
  // already drew, so no upgrade changes a page. No needsResave: absent-key-adopts-the-default is the
  // established pattern here (see the per-mode sizes below).
  interlinearAnnotationShade = clamp(doc["interlinearAnnotationShade"] | (uint8_t)LINGUA_BLACK,
                                     (uint8_t)LINGUA_SHADE_COUNT, (uint8_t)LINGUA_BLACK);
  // Absent key adopts ANNOTATION_8PT, the face the rows were fixed at before the row existed, so an
  // upgrade re-lays out nothing. Mirrors the struct initializer in CrossPointSettings.h.
  interlinearAnnotationSize = clamp(doc["interlinearAnnotationSize"] | (uint8_t)ANNOTATION_8PT,
                                    (uint8_t)INTERLINEAR_ANNOTATION_SIZE_COUNT, (uint8_t)ANNOTATION_8PT);
  interlinearToggleByLongPress = clamp(doc["interlinearToggleByLongPress"] | (uint8_t)1, (uint8_t)2, (uint8_t)1);
  interlinearToggleButtons = clamp(doc["interlinearToggleButtons"] | (uint8_t)OVERLAY_BUTTONS_SIDE,
                                   (uint8_t)OVERLAY_BUTTONS_COUNT, (uint8_t)OVERLAY_BUTTONS_SIDE);
  sideBySideTranslationShade = clamp(doc["sideBySideTranslationShade"] | (uint8_t)LINGUA_BLACK,
                                     (uint8_t)LINGUA_SHADE_COUNT, (uint8_t)LINGUA_BLACK);
  // Per-mode translated-text sizes. ArduinoJson's `|` yields its right operand when the key is
  // ABSENT (or holds a value that will not convert), so a settings.json written before these keys
  // existed — every existing install, since all three names are new — adopts the per-mode DEFAULT
  // below, and only a key that is present and in range can override it. The defaults mirror the
  // struct initializers in CrossPointSettings.h: Interleaved matched the body text before this row
  // existed, and both overlays were always drawn one step smaller, so this load path reproduces the
  // pre-split behaviour byte for byte instead of resetting every user to Same.
  interleavedTranslationSize = clamp(doc["interleavedTranslationSize"] | (uint8_t)SIZE_SAME,
                                     (uint8_t)TRANSLATION_SIZE_COUNT, (uint8_t)SIZE_SAME);
  tooltipTranslationSize = clamp(doc["tooltipTranslationSize"] | (uint8_t)SIZE_SMALLER, (uint8_t)TRANSLATION_SIZE_COUNT,
                                 (uint8_t)SIZE_SMALLER);
  pageTranslationSize =
      clamp(doc["pageTranslationSize"] | (uint8_t)SIZE_SMALLER, (uint8_t)TRANSLATION_SIZE_COUNT, (uint8_t)SIZE_SMALLER);
  // Display mode, with the retired-hole migration. Values 1 and 2 were the separate "Dimmed" and
  // "Dimmed Light" modes; they are now ONE mode (LINGUA_INTERLEAVED) plus the translationShade colour
  // sub-setting, so a stored 1/2 folds into that pair and requests a resave — same needsResave
  // mechanism as the font-size rescale and the OpenDyslexic family remap above. Anything else out
  // of range clamps to LINGUA_NORMAL. These two branches are exhaustive over the stored value, and
  // the migration branch runs FIRST, so translationDisplayMode can never come out of a load
  // holding a retired hole.
  const uint8_t storedDisplayMode = doc["translationDisplayMode"] | (uint8_t)LINGUA_NORMAL;
  if (storedDisplayMode == LINGUA_LEGACY_DIMMED || storedDisplayMode == LINGUA_LEGACY_DIMMED_LIGHT) {
    translationDisplayMode = LINGUA_INTERLEAVED;
    translationShade = (storedDisplayMode == LINGUA_LEGACY_DIMMED_LIGHT) ? SHADE_DIMMED_LIGHT : SHADE_DIMMED;
    migrated = true;
  } else {
    translationDisplayMode = clamp(storedDisplayMode, (uint8_t)LINGUA_MODE_COUNT, (uint8_t)LINGUA_NORMAL);
  }
  // Tooltip / Page Translation overlay controls: 0/1 selectors clamped to their enum counts. An
  // ABSENT key falls back to the feature default (SIDE buttons, TURN_PAGE nav) rather than 0 — a
  // settings.json written before these defaults changed had no key, so it should adopt the new
  // default too.
  tooltipButtons = clamp(doc["tooltipButtons"] | (uint8_t)OVERLAY_BUTTONS_SIDE, (uint8_t)OVERLAY_BUTTONS_COUNT,
                         (uint8_t)OVERLAY_BUTTONS_SIDE);
  tooltipBehavior = clamp(doc["tooltipBehavior"] | (uint8_t)TOOLTIP_NAV_TURN_PAGE, (uint8_t)TOOLTIP_NAVIGATION_COUNT,
                          (uint8_t)TOOLTIP_NAV_TURN_PAGE);
  // The key was "modalButtons" until the mode was renamed to Page Translation. Fall back to the
  // legacy key so an existing button choice is not silently reset to the default, and request a
  // resave so the file is rewritten under the new name — same needsResave mechanism as the
  // sleepTimeout and font-size migrations above. The legacy value is only consulted when the new
  // key is absent (the `|` default chain), so a file carrying both prefers the new one.
  const uint8_t legacyPageTranslationButtons = doc["modalButtons"] | (uint8_t)OVERLAY_BUTTONS_SIDE;
  if (doc["pageTranslationButtons"].isNull() && !doc["modalButtons"].isNull()) {
    migrated = true;
  }
  pageTranslationButtons = clamp(doc["pageTranslationButtons"] | legacyPageTranslationButtons,
                                 (uint8_t)OVERLAY_BUTTONS_COUNT, (uint8_t)OVERLAY_BUTTONS_SIDE);
  // Word Lens. An absent key (every install before the mode existed) adopts the default.
  wordLensLevel = clamp(doc["wordLensLevel"] | (uint8_t)2, (uint8_t)6, (uint8_t)2);
  wordLensPageButtons = clamp(doc["wordLensPageButtons"] | (uint8_t)OVERLAY_BUTTONS_SIDE,
                              (uint8_t)OVERLAY_BUTTONS_COUNT, (uint8_t)OVERLAY_BUTTONS_SIDE);
  wordLensNavigation = clamp(doc["wordLensNavigation"] | (uint8_t)TOOLTIP_NAV_TURN_PAGE,
                             (uint8_t)TOOLTIP_NAVIGATION_COUNT, (uint8_t)TOOLTIP_NAV_TURN_PAGE);
  wordLensEmptyStrips = clamp(doc["wordLensEmptyStrips"] | (uint8_t)WORD_LENS_HIDE_EMPTY_STRIPS,
                              (uint8_t)WORD_LENS_EMPTY_STRIPS_COUNT, (uint8_t)WORD_LENS_HIDE_EMPTY_STRIPS);
  wordLensToggleByLongPress = clamp(doc["wordLensToggleByLongPress"] | (uint8_t)1, (uint8_t)2, (uint8_t)1);
  copyToField(wordLensHint, doc["wordLensHint"] | "", sizeof(wordLensHint));
  // A language code only (it names a pack file); anything else means automatic.
  for (const char* c = wordLensHint; *c; c++) {
    if (*c < 'a' || *c > 'z') {
      wordLensHint[0] = '\0';
      break;
    }
  }
  return migrated;
}

void CrossPointSettings::linguaFillRenderSpec(ReaderRenderSpec& spec) const {
  // Lingua: the cache key carries the LAYOUT the mode implies, never the mode itself.
  // Drawing-only differences (translationShade) and the overlay modes therefore do not invalidate
  // a cached section. The INTERLEAVED translated-text font does change line breaking, so it IS keyed
  // — and it is the only one of the three sizes that is, which is why this reads the Interleaved
  // accessor by name rather than a shared one: the tooltip and Page Translation sizes are composited
  // over a finished page and must never reach a spec.
  spec.lingua.layout = linguaLayoutForDisplayMode(translationDisplayMode);
  spec.lingua.translationFontId = getInterleavedTranslationFontId();
  // The Interlinear annotation face is the second layout-affecting size, keyed for the same reason
  // (it decides both the annotation row's wrap and its pitch) and normalized to 0 by Section for
  // every layout but Interlinear.
  spec.lingua.annotationFontId = getInterlinearAnnotationFontId();
  // Not a cache key: the app's sentence aligner, injected so lib/Epub owns the geometry and the app
  // owns the alignment heuristic it shares with the Tooltip mode.
  spec.lingua.interlinearPairFn = &interlinearPairSentences;
  // Word Lens: the open pack and level (0 / nullptr in every other mode). The service opens the pack
  // when the reader prepares a section; reading it here has no side effects.
  auto& wordLens = lingua::wordlens::WordLensService::instance();
  spec.lingua.wordLensKey = wordLens.cacheKey();
  spec.lingua.wordLensSource = wordLens.glossSource();
}

LinguaLayout CrossPointSettings::linguaLayoutForDisplayMode(const uint8_t mode) {
  return LinguaModeRegistry::layoutFor(static_cast<LINGUA_MODE>(mode));
}

int CrossPointSettings::translationFontIdForSize(const uint8_t sizeSetting) const {
  // 0 == "same as the body font", which is both the SIZE_SAME answer and the graceful answer when
  // the active family ships no smaller face: smallerReaderFontId() returns 0 there, so a stored
  // SIZE_SMALLER degrades to Same WITHOUT rewriting the setting (switch back to a family that has a
  // smaller face and the choice is still there — and no SPIFFS write happened to preserve it).
  if (sizeSetting != SIZE_SMALLER) return 0;
  return smallerReaderFontId();
}

int CrossPointSettings::getInterleavedTranslationFontId() const {
  // The one size that is a LAYOUT input. Both the cache key (LinguaRenderSpec::translationFontId)
  // and LinguaReaderIntegration's render-time font set read it through here, so changing it
  // invalidates exactly the sections whose line breaking it can move, and a page is always drawn in
  // the fonts it was measured with. The overlay sizes deliberately have no path to either.
  //
  // Gated on the mode being Interleaved, and this is the ONLY place that gate can live: Normal and
  // Interleaved collapse onto the same LinguaLayout::Both (their pages differ only in how translated
  // words are drawn), so the layout engine cannot tell them apart -- yet Normal must keep the
  // translation at body size, because presenting the two languages as one undifferentiated flow is
  // the entire point of that mode. A stored Smaller therefore sits dormant while the mode is anything
  // but Interleaved and returns the instant it is selected again, with no SPIFFS write either way.
  // (Interlinear has its OWN layout and its own font slot -- see getInterlinearAnnotationFontId --
  // so it neither reads nor is affected by this size.)
  if (translationDisplayMode != LINGUA_INTERLEAVED) return 0;
  return translationFontIdForSize(interleavedTranslationSize);
}

int CrossPointSettings::getInterlinearAnnotationFontId() const {
  // Same shape as getInterleavedTranslationFontId: mode-gated here, because the layout engine only
  // ever sees a LinguaLayout and must not carry mode semantics. Feeds BOTH the section cache key
  // (LinguaRenderSpec::annotationFontId) and LinguaReaderIntegration's render-time font set, so an
  // annotation row is always drawn in the face it was measured and advanced with.
  //
  // THE single place the annotation face is chosen. All three point sizes map to UI faces registered
  // unconditionally at startup (src/main.cpp), so no build gains a font for this setting that it did
  // not already carry and the slim build has every option; SD-card font families register their own
  // faces under the same ids (SdCardFontSystem), so this follows the active family there too.
  // Word Lens strips are annotation rows too, and share Interlinear's Annotation Size.
  if (translationDisplayMode != LINGUA_INTERLINEAR && translationDisplayMode != LINGUA_WORD_LENS) return 0;
  if (!interlinearAnnotationScriptSupported()) return 0;
  switch (static_cast<INTERLINEAR_ANNOTATION_SIZE>(interlinearAnnotationSize)) {
    case ANNOTATION_10PT:
      return UI_10_FONT_ID;
    case ANNOTATION_12PT:
      return UI_12_FONT_ID;
    case ANNOTATION_8PT:
    case INTERLINEAR_ANNOTATION_SIZE_COUNT:
      break;
  }
  return SMALL_FONT_ID;  // ANNOTATION_8PT, and the out-of-range answer: 8pt is the default
}

bool CrossPointSettings::interlinearAnnotationScriptSupported() const {
  // edslab_ui_8_regular uses EdsLab for Latin/Cyrillic and UI fallbacks for
  // Vietnamese, Hebrew and Arabic. It still has no Greek, Devanagari, Thai,
  // kana, Hangul or CJK. For an uncovered target every glyph would render as
  // U+FFFD, and a CJK target is worse than missing: drawText reroutes any CJK-bearing string to a
  // fallback face whose advanceY differs from the height the row was measured and advanced with, so
  // the row would overflow its box and collide with the source line.
  //
  // Returning false makes getInterlinearAnnotationFontId() hand back 0, i.e. the BODY font: the rows
  // still sit above their sentences and the layout is still correct, they are simply not small. That
  // is the intended v1 degradation, and it is the ONLY thing this predicate does -- it is a face
  // decision, not a suppression.
  //
  // Hebrew/Arabic/Persian are here for GLYPH COVERAGE alone, like every other entry -- but note that
  // an RTL TARGET is also the one case where sentence sync is deliberately given up. An LTR
  // translation starts at the x its source sentence starts at (the tracked-word report); an RTL one
  // is flipped onto its own natural margin by extractLine and measured against (measure - indent), so
  // a positive indent would push it backwards, away from its sentence. buildAnnotationChunks drops
  // the indent for those targets: the strip is still exactly one per source line and still directly
  // above it, it is simply flush right rather than synced sentence by sentence. See
  // buildAnnotationChunks in InterlinearLayout.cpp and the "Interlinear
  // line parity" section of docs/crosslingua/file-formats.md.
  //
  // Listed by BCP-47 code rather than by table index so the list survives LANGUAGES[] being extended;
  // a language added there is treated as supported, which is right for the Latin/Cyrillic ones that
  // dominate the list and shows replacement glyphs (not a crash) for a new unsupported script.
  static constexpr const char* UNSUPPORTED_TARGETS[] = {"ar", "el", "fa", "he",    "hi",
                                                        "ja", "ko", "th", "zh-CN", "zh-TW"};
  if (translationLanguage >= LanguagePickerActivity::NUM_LANGUAGES) return false;  // unset target
  const char* code = LanguagePickerActivity::LANGUAGES[translationLanguage].code;
  for (const char* unsupported : UNSUPPORTED_TARGETS) {
    if (std::strcmp(code, unsupported) == 0) return false;
  }
  return true;
}

int CrossPointSettings::getTooltipTranslationFontId() const { return translationFontIdForSize(tooltipTranslationSize); }

int CrossPointSettings::getPageTranslationOverlayFontId() const {
  return translationFontIdForSize(pageTranslationSize);
}

int CrossPointSettings::smallerReaderFontId() const {
  // SD card family: the manager keeps exactly ONE reader-size face loaded and
  // SdCardFontSystem::resolveFontId() ignores its pointSize argument by design
  // (see SdCardFontSystem::resolveFontId), so there is no smaller SD face to drop to — SD families
  // simply have no Smaller option.
  if (sdFontFamilyName[0] != '\0' && sdFontIdResolver) {
    if (sdFontIdResolver(sdFontResolverCtx, sdFontFamilyName, fontPointSize) != 0) return 0;
    // The named family has no loaded face; fall through to the built-in ladder, exactly as
    // getReaderFontId() does, so both agree on which family is actually rendering.
  }

  // Built-in families ship exactly BUILTIN_READER_POINT_SIZES. Snap first (fontPointSize may still
  // carry a size only an SD family had), then step one entry down.
  constexpr size_t kCount = std::size(BUILTIN_READER_POINT_SIZES);
  const uint8_t body = snapToNearestPointSize(BUILTIN_READER_POINT_SIZES, kCount, fontPointSize);
  size_t idx = 0;
  while (idx < kCount && BUILTIN_READER_POINT_SIZES[idx] != body) idx++;
  if (idx == 0 || idx >= kCount) return 0;  // already the smallest size this family ships
  const uint8_t pt = BUILTIN_READER_POINT_SIZES[idx - 1];
  return fontFamily == EDSLAB ? edslabReaderFontId(pt) : notoSansReaderFontId(pt);
}
