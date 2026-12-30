  // Lingua members of ParsedText (Epub/ParsedText.h). Those ParsedText.cpp itself calls are defined in
  // hooks/ParsedTextLingua.inl, the rest in layout/ParsedTextLingua.cpp.
  public:
  // Where a PRE-layout token ended up once the block was broken into lines. Tracked words are a pure
  // report: they never influence the layout.
  struct TrackedWordPos {
    static constexpr uint16_t NOT_PLACED = 0xFFFF;
    uint16_t line = NOT_PLACED;  // ordinal among the lines actually emitted
    int16_t x = 0;               // final x within the block's measure
    bool startsLine = false;     // first logical word of that line
  };
  using LineSink = std::function<void(std::unique_ptr<TextBlock>, uint32_t)>;

  // layoutAndExtractLines() for the whole block, reporting where each of `wordIndices` (ascending) landed.
  // `positions` is filled 1:1; a word whose line was dropped stays NOT_PLACED.
  void layoutTracked(const GfxRenderer& renderer, int fontId, uint16_t viewportWidth, const LineSink& processLine,
                     bool includeLastLine, int8_t characterSpacing, uint8_t wordSpacingPercent, const bool* stopRequested,
                     std::vector<uint16_t> wordIndices, std::vector<TrackedWordPos>& positions);
  // Lays out and consumes one line at `width`. False when the line was lost to OOM or nothing is left.
  bool extractNextLine(const GfxRenderer& renderer, int fontId, uint16_t width,
                       const std::function<void(std::unique_ptr<TextBlock>)>& processLine, int8_t characterSpacing = 0,
                       uint8_t wordSpacingPercent = 100);

  // First-line indent of a paragraph that sets none of its own, as resolveFirstLineIndent() computes it.
  static int defaultFirstLineIndent(const GfxRenderer& renderer, int fontId, uint8_t paragraphIndentSpaces,
                                    uint8_t wordSpacingPercent = 100);
  void reserveAdditionalWords(size_t additionalTokens);
  std::string_view wordViewAt(const size_t index) const {
    return index < words.size() ? wordStore.view(words[index]) : std::string_view{};
  }
  const char* wordCStrAt(const size_t index) const { return index < words.size() ? wordStore.cstr(words[index]) : ""; }
  bool wordAttachesToPrevious(const size_t index) const { return index < wordContinues.size() && wordContinues[index]; }
  bool containsRtlWord() const { return hasRtlWord; }

  // State of the words added next: `translated` picks ink and hyphenation, `inserted` marks a sidecar's
  // added translation, which has no position in the original text.
  void setLinguaTranslatedInput(const bool translated, const bool inserted = false) {
    linguaTranslatedInput = translated;
    linguaInsertedInput = inserted;
    linguaDropInput = false;
  }
  // Ignore every word added until the next setLinguaTranslatedInput().
  void setLinguaDropInput() { linguaDropInput = true; }
  bool linguaWordTranslatedAt(const size_t index) const {
    return index < linguaTranslated.size() && linguaTranslated[index];
  }

  private:
  std::vector<uint16_t> trackedWords;
  std::vector<TrackedWordPos>* trackedOut = nullptr;  // set only during layoutTracked()
  size_t linguaLinesEmitted = 0;
  // Empty until the first set token, then one flag per word.
  std::vector<bool> linguaTranslated;
  std::vector<bool> linguaInserted;
  bool linguaTranslatedInput = false;
  bool linguaInsertedInput = false;
  bool linguaDropInput = false;
  void linguaOnTokenPushed();
  void linguaOnWordSplit(size_t wordIndex);
  void linguaErasePrefix(size_t consumed);
  void finishLinguaLine(TextBlock& block, size_t lastBreakAt, size_t lineBreak, bool willReorder,
                        const std::vector<int16_t>& lineXPos);
