#pragma once

#include <Epub/Page.h>
#include <GfxRenderer.h>

#include <algorithm>

namespace lingua {

// The page word at a tap, counted over the page's text lines, or -1. The tap must be on the word's own height and
// at most SLOP px beside a word, which covers the gaps between words.
inline int pageWordAt(const GfxRenderer& renderer, const Page& page, const int fontId, const int x, const int y) {
  constexpr int SLOP = 16;
  int word = -1;
  int best = SLOP + 1;
  int idx = 0;
  for (const auto& el : page.elements) {
    if (el->getTag() != TAG_PageLine) continue;
    const auto* line = static_cast<const PageLine*>(el.get());
    const auto& block = line->getBlock();
    const int lineFont = TextBlock::renderFontId(renderer, block->blockFontId(fontId), fontId);
    const int top = line->yPos + block->getRubyShift(renderer.getFontAscenderSize(lineFont));
    for (uint16_t i = 0; i < block->wordCount(); i++, idx++) {
      const int wordFont = TextBlock::renderFontId(renderer, block->wordFontId(i, fontId), fontId);
      const int wordTop = top + block->wordYOffset(renderer, fontId, i);
      if (y < wordTop || y >= wordTop + renderer.getLineHeight(wordFont)) continue;
      const int left = block->wordXpos(i) + line->xPos;
      const int right = left + renderer.getTextWidth(wordFont, block->wordText(i), block->wordStyle(i));
      const int distance = std::max({0, left - x, x - right});
      if (distance < best) {
        best = distance;
        word = idx;
      }
    }
  }
  return word;
}

}  // namespace lingua
