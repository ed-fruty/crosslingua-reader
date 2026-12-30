#pragma once

#include <cstdint>

#include "modules/lingua/layout/LinguaLayout.h"
#include "modules/lingua/modes/interlinear/InterlinearAnnotation.h"
#include "modules/lingua/modes/word_lens/WordLensGlossSource.h"

// Lingua part of ReaderRenderSpec. For the two font ids 0, and only 0, means "same as the reader
// font": font ids are signed hashes, so negative ids are normal.
struct LinguaRenderSpec {
  // The page LAYOUT the display mode implies, not the mode: modes with identical pages share one
  // layout, so switching between them is a cache hit. See LinguaLayout.h.
  LinguaLayout layout = LinguaLayout::Both;
  // Fonts translated text and annotation rows are laid out in. Cache keys only for the layouts that
  // use them; Section normalizes them to 0 for the others (LinguaCacheKey.h).
  int translationFontId = 0;
  int annotationFontId = 0;
  // Identity of the gloss pack plus the reader level, 0 when no pack is open. A cache key under WordLens.
  uint32_t wordLensKey = 0;

  // NOT cache keys: the sentence aligner is a pure function of the two texts, and what the gloss
  // source answers is fully determined by wordLensKey. nullptr: no annotations / no strips.
  InterlinearPairFn interlinearPairFn = nullptr;
  WordLensGlossSource* wordLensSource = nullptr;

  // Part of readerRenderSpecSignature(): the layout and its fonts move page-local word ordinals. The
  // default adds nothing, so plain books keep upstream's signature.
  template <typename Mix>
  void mixInto(Mix&& mix) const {
    if (layout == LinguaLayout::Both && translationFontId == 0 && annotationFontId == 0 && wordLensKey == 0) return;
    mix(static_cast<uint8_t>(layout));
    mix(static_cast<uint32_t>(translationFontId));
    mix(static_cast<uint32_t>(annotationFontId));
    mix(wordLensKey);
  }
};
