  // Lingua members of Page (Epub/Page.h); defined in hooks/PageLingua.inl.
  public:
  // Range of original paragraphs on this page, for the overlays. -1 = none.
  int16_t firstParagraphIdx = -1;
  int16_t lastParagraphIdx = -1;

  private:
  void serializeLinguaFields(HalFile& file) const;
  void deserializeLinguaFields(HalFile& file);
