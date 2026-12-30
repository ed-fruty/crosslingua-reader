// CrossLingua fork: ParsedText members used only by the Lingua layouts, kept out of the upstream
// ParsedText.cpp so upstream changes there merge cleanly. Declared in ParsedText.h's Lingua block.
#include <Epub/ParsedText.h>
#include <GfxRenderer.h>

#include <algorithm>

int ParsedText::defaultFirstLineIndent(const GfxRenderer& renderer, const int fontId,
                                       const uint8_t paragraphIndentSpaces, const uint8_t wordSpacingPercent) {
  if (paragraphIndentSpaces == 0) return 0;
  // Same arithmetic as resolveFirstLineIndent()'s default branch (scaleSpace in ParsedText.cpp).
  const int space = renderer.getSpaceWidth(fontId, EpdFontFamily::REGULAR);
  const int scaled = wordSpacingPercent == 100 ? space : (space * wordSpacingPercent + 50) / 100;
  return scaled * paragraphIndentSpaces;
}

// Only the std::vector arrays are reserved: words and rubyTexts are std::deque (chunked growth, no
// reserve()/capacity() and no large contiguous reallocation to avoid). wordStyles' capacity gauges
// them all since every push keeps the arrays in lockstep.
void ParsedText::reserveAdditionalWords(const size_t additionalTokens) {
  if (additionalTokens == 0) return;
  const size_t requiredSize = words.size() + additionalTokens;
  if (wordStyles.capacity() >= requiredSize) return;

  size_t newCapacity = wordStyles.capacity();
  if (newCapacity < 16) {
    newCapacity = 16;
  }
  while (newCapacity < requiredSize) {
    newCapacity *= 2;
  }

  wordStyles.reserve(newCapacity);
  wordContinues.reserve(newCapacity);
  wordNoSpaceBefore.reserve(newCapacity);
  wordFocusBoundary.reserve(newCapacity);
  wordLinkIds.reserve(newCapacity);
  wordSizeSlots.reserve(newCapacity);
  wordVisibleOffsetDeltas.reserve(newCapacity);
}

void ParsedText::layoutTracked(const GfxRenderer& renderer, const int fontId, const uint16_t viewportWidth,
                               const LineSink& processLine, const bool includeLastLine, const int8_t characterSpacing,
                               const uint8_t wordSpacingPercent, const bool* stopRequested,
                               std::vector<uint16_t> wordIndices, std::vector<TrackedWordPos>& positions) {
  trackedWords = std::move(wordIndices);
  positions.assign(trackedWords.size(), TrackedWordPos{});
  trackedOut = &positions;
  linguaLinesEmitted = 0;
  layoutAndExtractLines(renderer, fontId, viewportWidth, processLine, includeLastLine, characterSpacing,
                        wordSpacingPercent, SIZE_MAX, stopRequested);
  trackedOut = nullptr;
  trackedWords.clear();
}

bool ParsedText::extractNextLine(const GfxRenderer& renderer, const int fontId, const uint16_t width,
                                 const std::function<void(std::unique_ptr<TextBlock>)>& processLine,
                                 const int8_t characterSpacing, const uint8_t wordSpacingPercent) {
  bool emitted = false;
  layoutAndExtractLines(
      renderer, fontId, width,
      [&](std::unique_ptr<TextBlock> line, uint32_t) {
        emitted = true;
        processLine(std::move(line));
      },
      /*includeLastLine=*/true, characterSpacing, wordSpacingPercent, /*maxLines=*/1);
  return emitted;
}
