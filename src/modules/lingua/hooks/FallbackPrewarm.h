#pragma once

#include <EpdFontFamily.h>
#include <FontDecompressor.h>
#include <Utf8.h>

// Letters a built-in font borrows from its glyph fallback (EdsLab from Noto Sans) are decompressed with the
// page too. Without this every one of them unpacks its whole group again while the page is drawn.
inline void linguaPrewarmFallbackGlyphs(FontDecompressor& decompressor, const EpdFontFamily& family,
                                        const EpdFontFamily::Style style, const char* utf8Text) {
  if (!family.hasGlyphFallback()) return;
  const EpdFontData* own = family.getData(style);
  const EpdFontData* fallback = nullptr;
  char missing[256];  // about 85 distinct letters; any others load on demand
  char* out = missing;
  const auto* cursor = reinterpret_cast<const unsigned char*>(utf8Text);
  while (const uint32_t cp = utf8NextCodepoint(&cursor)) {
    if (out - missing > static_cast<int>(sizeof(missing)) - 5) break;
    EpdGlyph scratch;
    GlyphBitmapSource source;
    if (!family.getGlyphMetrics(cp, scratch, style, &source) || source.font == own || !source.font) continue;
    fallback = source.font;
    out = utf8AppendCodepoint(out, cp);
  }
  *out = '\0';
  if (fallback && fallback->groups) decompressor.prewarmCache(fallback, missing);
}
