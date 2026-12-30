// Lingua members of PageLine and Page. Included once, at the end of Page.cpp, so every target that
// compiles Page.cpp links them.

void PageLine::renderLingua(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  const PageFontSet fonts = PageFontSet::resolve(fontId);
  if (isLinguaAnnotation() && !fonts.annotationVisible) return;
  const linguaInk::ForcedScope ink(fonts.inkForRole(fontRole));
  block->render(renderer, fonts.forRole(fontRole), xPos + xOffset, yPos + yOffset);
}

bool PageLine::serializeLinguaFields(HalFile& file) const {
  serialization::writePod(file, paragraphIdx);
  serialization::writePod(file, static_cast<uint8_t>(fontRole));
  return block->linguaTranslatedWords().serialize(file, block->wordCount());
}

bool PageLine::deserializeLinguaFields(HalFile& file) {
  serialization::readPod(file, paragraphIdx);
  // An unknown role means a corrupt file: draw it as body text.
  uint8_t roleByte = 0;
  serialization::readPod(file, roleByte);
  fontRole = (roleByte <= static_cast<uint8_t>(LineFontRole::Annotation)) ? static_cast<LineFontRole>(roleByte)
                                                                          : LineFontRole::Body;
  return block->linguaTranslatedWords().deserialize(file, block->wordCount());
}

void Page::serializeLinguaFields(HalFile& file) const {
  serialization::writePod(file, firstParagraphIdx);
  serialization::writePod(file, lastParagraphIdx);
}

void Page::deserializeLinguaFields(HalFile& file) {
  serialization::readPod(file, firstParagraphIdx);
  serialization::readPod(file, lastParagraphIdx);
}
