#include "EdsLabFonts.h"

#include <EpdFont.h>
#include <EpdFontFamily.h>
#include <GfxRenderer.h>

#include "fontIds.h"

namespace {
EpdFont edslab14RegularFont(&edslab_14_regular);
EpdFont edslab14BoldFont(&edslab_14_bold);
EpdFont edslab14ItalicFont(&edslab_14_italic);
EpdFont edslab14BoldItalicFont(&edslab_14_bolditalic);
EpdFontFamily edslab14FontFamily(14, &edslab14RegularFont, &edslab14BoldFont, &edslab14ItalicFont,
                                 &edslab14BoldItalicFont);
#ifndef OMIT_FONTS
EpdFont edslab12RegularFont(&edslab_12_regular);
EpdFont edslab12BoldFont(&edslab_12_bold);
EpdFont edslab12ItalicFont(&edslab_12_italic);
EpdFont edslab12BoldItalicFont(&edslab_12_bolditalic);
EpdFontFamily edslab12FontFamily(12, &edslab12RegularFont, &edslab12BoldFont, &edslab12ItalicFont,
                                 &edslab12BoldItalicFont);
EpdFont edslab16RegularFont(&edslab_16_regular);
EpdFont edslab16BoldFont(&edslab_16_bold);
EpdFont edslab16ItalicFont(&edslab_16_italic);
EpdFont edslab16BoldItalicFont(&edslab_16_bolditalic);
EpdFontFamily edslab16FontFamily(16, &edslab16RegularFont, &edslab16BoldFont, &edslab16ItalicFont,
                                 &edslab16BoldItalicFont);
EpdFont edslab18RegularFont(&edslab_18_regular);
EpdFont edslab18BoldFont(&edslab_18_bold);
EpdFont edslab18ItalicFont(&edslab_18_italic);
EpdFont edslab18BoldItalicFont(&edslab_18_bolditalic);
EpdFontFamily edslab18FontFamily(18, &edslab18RegularFont, &edslab18BoldFont, &edslab18ItalicFont,
                                 &edslab18BoldItalicFont);
// 8 pt EdsLab: the small annotation face (translation/interlinear text), kept in
// the reading family so a slab-serif page never mixes in a grotesque. Not a
// selectable body size — BUILTIN_READER_POINT_SIZES stays 12/14/16/18.
EpdFont edslab8RegularFont(&edslab_8_regular);
EpdFontFamily edslab8FontFamily(8, &edslab8RegularFont);
#endif  // OMIT_FONTS
}  // namespace

void insertEdsLabFonts(GfxRenderer& renderer) {
  // Letters EdsLab lacks (Vietnamese, Kazakh, Belarusian...) come from the built-in Noto Sans of the same size.
  renderer.insertFont(EDSLAB_14_FONT_ID, edslab14FontFamily);
  renderer.setGlyphFallbackFont(EDSLAB_14_FONT_ID, NOTOSANS_14_FONT_ID);
#ifndef OMIT_FONTS
  renderer.insertFont(EDSLAB_12_FONT_ID, edslab12FontFamily);
  renderer.insertFont(EDSLAB_16_FONT_ID, edslab16FontFamily);
  renderer.insertFont(EDSLAB_18_FONT_ID, edslab18FontFamily);
  renderer.insertFont(EDSLAB_8_FONT_ID, edslab8FontFamily);
  renderer.setGlyphFallbackFont(EDSLAB_12_FONT_ID, NOTOSANS_12_FONT_ID);
  renderer.setGlyphFallbackFont(EDSLAB_16_FONT_ID, NOTOSANS_16_FONT_ID);
  renderer.setGlyphFallbackFont(EDSLAB_18_FONT_ID, NOTOSANS_18_FONT_ID);
  renderer.setGlyphFallbackFont(EDSLAB_8_FONT_ID, SMALL_FONT_ID);
#endif  // OMIT_FONTS
}
