#!/bin/bash
# Generate the EdsLab headers. Upstream's families stay in convert-builtin-fonts.sh.

set -e

cd "$(dirname "$0")"

READER_FONT_STYLES=("Regular" "Italic" "Bold" "BoldItalic")
UI_FONT_STYLES=("Regular" "Bold")

# EdsLab, the built-in default reading family. Edit THIS line to add or drop a
# reader point size, then re-run:
#   bash lib/EpdFont/scripts/convert-crosslingua-fonts.sh
#   bash lib/EpdFont/scripts/build-crosslingua-font-ids.sh   # see the note in that script
# Adding/removing a size also needs: a matching #include in builtinFonts/all.h,
# the EpdFont/EpdFontFamily globals + insertFont() call in src/main.cpp, the
# EDSLAB_<size>_FONT_ID entry in build-crosslingua-font-ids.sh, the switch in
# CrossPointSettings::getReaderFontId(), and BUILTIN_READER_POINT_SIZES in
# src/ReaderFontSizes.h. Changing font *content* changes the ids, which
# invalidates every cached page layout on the SD card (by design).
EDSLAB_FONT_SIZES=(12 14 16 18)
# Extra EdsLab faces outside the reader matrix, "<size>:<Style>" pairs. These are
# NOT user-selectable body sizes (BUILTIN_READER_POINT_SIZES stays 12/14/16/18) —
# 8pt regular is the small annotation face (the counterpart to notosans_8_regular),
# kept in the family so a slab-serif body page never mixes in a grotesque.
# Add e.g. 10:Regular here to ship a 10pt face, then re-run the two commands above.
EDSLAB_EXTRA_FACES=(8:Regular)

for size in ${EDSLAB_FONT_SIZES[@]}; do
  for style in ${READER_FONT_STYLES[@]}; do
    font_name="edslab_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/EdsLab/EdsLab-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $size $font_path --2bit --compress --pnum --zopfli > $output_path
    echo "Generated $output_path"
  done
done

for face in ${EDSLAB_EXTRA_FACES[@]}; do
  size="${face%%:*}"
  style="${face##*:}"
  font_name="edslab_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
  font_path="../builtinFonts/source/EdsLab/EdsLab-${style}.ttf"
  output_path="../builtinFonts/${font_name}.h"
  python fontconvert.py $font_name $size $font_path --2bit --compress --pnum > $output_path
  echo "Generated $output_path"
done

# Keep the public/upstream UI slots named 10 and 12. CrossLingua renders the
# primary UI_10 slot with an 11-point EdsLab face for legibility.
EDSLAB_UI_FONT_SPECS=("10:11" "12:12")

# The Arabic set is upstream's, so both UI faces cover the same text.
eval "$(sed -n '/^ARABIC_INTERVALS=(/,/^)/p' convert-builtin-fonts.sh)"
: "${ARABIC_INTERVALS:?not found in convert-builtin-fonts.sh}"

for spec in ${EDSLAB_UI_FONT_SPECS[@]}; do
  slot="${spec%%:*}"
  point_size="${spec##*:}"
  for style in ${UI_FONT_STYLES[@]}; do
    # EdsLab is the CrossLingua UI face. Script-specific fonts remain later in
    # the stack as fallbacks for glyphs EdsLab does not ship.
    font_name="edslab_ui_${slot}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/EdsLab/EdsLab-${style}.ttf"
    hebrew_path="../builtinFonts/source/NotoSansHebrew/NotoSansHebrew-${style}.ttf"
    arabic_path="../builtinFonts/source/NotoSansArabic/NotoSansArabic-${style}.ttf"
    # Append the Vietnamese Ubuntu cut for any Latin Extended Additional glyph
    # EdsLab does not ship. The font stack keeps EdsLab at highest priority.
    viet_path="../builtinFonts/source/Ubuntu/Ubuntu-Vietnamese-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $point_size $font_path $hebrew_path $arabic_path $viet_path \
      --additional-intervals 0x05D0,0x05EA "${ARABIC_INTERVALS[@]}" > $output_path
    echo "Generated $output_path"
  done
done

python fontconvert.py edslab_ui_8_regular 8 \
  ../builtinFonts/source/EdsLab/EdsLab-Regular.ttf \
  ../builtinFonts/source/NotoSansHebrew/NotoSansHebrew-Regular.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Regular.ttf \
  ../builtinFonts/source/Ubuntu/Ubuntu-Vietnamese-Regular.ttf \
  --additional-intervals 0x05D0,0x05EA "${ARABIC_INTERVALS[@]}" > ../builtinFonts/edslab_ui_8_regular.h

echo ""
echo "Running compression verification..."
python verify_compression.py ../builtinFonts/
