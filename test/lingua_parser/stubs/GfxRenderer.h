#pragma once

// Upstream's fixture renderer plus what the fork tests need: a draw log with the translated-word flag,
// and the font cache Section asks for.
#define GfxRenderer UpstreamGfxRenderer
#include_next <GfxRenderer.h>
#undef GfxRenderer

#include <utility>
#include <vector>

#include "modules/lingua/hooks/InkState.h"

class FontCacheManager;

class GfxRenderer : public UpstreamGfxRenderer {
 public:
  FontCacheManager* getFontCacheManager() const { return nullptr; }
  // Every drawText appends (text, drawn as a translated word).
  mutable std::vector<std::pair<std::string, bool>>* drawLog = nullptr;
  template <typename Text, typename... Rest>
  void drawText(const int font, const int x, const int y, const Text& text, Rest... rest) const {
    if (drawLog) drawLog->emplace_back(drawnText(text), linguaInk::drawingTranslatedWord);
    UpstreamGfxRenderer::drawText(font, x, y, text, rest...);
  }

 private:
  static const char* drawnText(const char* text) { return text; }
  static const char* drawnText(const LaidOutText& text) { return text.text; }
};
