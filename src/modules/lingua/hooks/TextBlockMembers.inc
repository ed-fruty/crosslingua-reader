  // Lingua members of TextBlock (Epub/blocks/TextBlock.h).
  public:
  // Which words are translated text. Not part of serialize(): PageLine's Lingua fields persist it.
  bool linguaWordTranslated(const uint16_t i) const { return linguaTranslated.test(i); }
  LinguaWordFlags& linguaTranslatedWords() { return linguaTranslated; }
  const LinguaWordFlags& linguaTranslatedWords() const { return linguaTranslated; }
  // Mark word i as having no position in the original text (a sidecar's inserted translation).
  void linguaClearSourceRange(const uint16_t i) { const_cast<SourceRange*>(sourceRanges)[i] = SourceRange{}; }

  private:
  LinguaWordFlags linguaTranslated;
