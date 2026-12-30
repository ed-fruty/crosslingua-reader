#pragma once

// CrossLingua fork: gray ink for translated text, applied at the two glyph draw points of
// GfxRenderer.cpp (renderCharScaled / renderCharImpl) so the upstream draw code stays verbatim.

#include <BitmapHelpers.h>
#include <GfxRenderer.h>

#include <cstring>

#include "InkState.h"

namespace linguaInk {

// 0 = black (no Lingua ink); 1 = dark gray; 2 = light gray. A per-role ink set by the line being
// drawn (PageLine::renderLingua -> ForcedScope) OVERRIDES the per-word translated flag
// (TextBlock::render -> WordScope), including with 0: a Lingua colour is a property of the
// whole line, and "black" has to be able to win over translated words. INHERIT means no line
// asked.
inline uint8_t currentLevel() {
  if (forcedLevel != INHERIT) return forcedLevel;
  return drawingTranslatedWord ? translationLevel : 0;
}

// Draws a glyph, or one row of a scaled glyph, in the current ink. `renderMode` is the mode the glyph
// path resolved (absolute planes force BW for plain text); the renderer's own mode is the pass.
//   BW pass: full coverage as ink, so the word stays visible without the gray pass.
//   Overlay gray planes: every inked pixel becomes that gray level of a 2bpp glyph, so the renderer
//   puts it in the right planes, also when it draws both at once (beginGrayPairTarget).
//   Absolute gray planes each hold their own image: write that plane's value of the level. The reader
//   never combines them with a gray pair.
inline void drawGlyph(const GfxRenderer& renderer, const uint8_t* bitmap, const int width, const int height,
                      const glyphBitmap::Frame& frame, const bool is2Bit, const GfxRenderer::RenderMode renderMode,
                      const bool pixelState) {
  const uint8_t level = currentLevel();
  const GfxRenderer::RenderMode passMode = renderer.getRenderMode();
  if (level == 0) {
    renderer.drawGlyphBitmap(bitmap, width, height, frame, is2Bit, renderMode, pixelState);
    return;
  }
  if (passMode == GfxRenderer::BW) {
    renderer.drawGlyphBitmap(bitmap, width, height, frame, is2Bit, GfxRenderer::BW, pixelState);
    return;
  }
  if (renderer.grayPlanesAreAbsolute()) {
    const bool black = grayPlanePixel(level, passMode == GfxRenderer::GRAYSCALE_MSB, true).black;
    renderer.drawGlyphBitmap(bitmap, width, height, frame, is2Bit, GfxRenderer::BW, black);
    return;
  }
  const uint8_t value = level == 1 ? 2 : 1;  // 2bpp glyph values: 1 light gray, 2 dark gray
  uint8_t row[64];                           // glyph widths fit uint8_t
  for (int y = 0; y < height; y++) {
    memset(row, 0, (width + 3) / 4);
    for (int x = 0; x < width; x++) {
      const int source = y * width + x;
      const bool ink = is2Bit ? (bitmap[source >> 2] >> (6 - (source & 3) * 2)) & 3
                              : (bitmap[source >> 3] >> (7 - (source & 7))) & 1;
      if (ink) row[x >> 2] |= static_cast<uint8_t>(value << (6 - (x & 3) * 2));
    }
    const glyphBitmap::Frame rowFrame{
        frame.x + y * frame.dyX, frame.y + y * frame.dyY, frame.dxX, frame.dxY, frame.dyX, frame.dyY};
    renderer.drawGlyphBitmap(row, width, 1, rowFrame, /*twoBit=*/true, passMode, pixelState);
  }
}

}  // namespace linguaInk
