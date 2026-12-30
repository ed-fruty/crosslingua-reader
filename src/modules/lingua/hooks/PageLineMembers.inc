  // Lingua members of PageLine (Epub/Page.h); defined in hooks/PageLingua.inl.
  public:
  // Original paragraph this line belongs to, for the overlays' line-to-paragraph mapping. -1 = unset.
  int16_t paragraphIdx = -1;
  // Which font the line draws in. Set at layout time from the role it was measured with, and resolved
  // against the page's PageFontSet when drawn.
  LineFontRole fontRole = LineFontRole::Body;
  // A strip the reader inserted, not the chapter's own text. Selection, clipping and page text skip it.
  bool isLinguaAnnotation() const { return fontRole == LineFontRole::Annotation; }

  private:
  // Draws the line in its role's font and ink.
  void renderLingua(GfxRenderer& renderer, int fontId, int xOffset, int yOffset);
  // The two fields above, then the TextBlock's translated-word flags, stored after the TextBlock.
  bool serializeLinguaFields(HalFile& file) const;
  bool deserializeLinguaFields(HalFile& file);
