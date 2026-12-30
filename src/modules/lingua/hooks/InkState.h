#pragma once

#include <cstdint>

// Gray ink of the text being drawn. Lives here rather than in GfxRenderer so upstream's renderer
// class stays unchanged; LinguaInk.h applies it at the glyph draw points. Render thread only.
namespace linguaInk {

// "No forced ink". Not 0: 0 is a real ink (black), and forcing black over a translated word must work.
constexpr uint8_t INHERIT = 0xFF;

inline uint8_t translationLevel = 0;  // of a translated word: 0 black, 1 dark gray, 2 light gray
inline uint8_t forcedLevel = INHERIT;
inline bool drawingTranslatedWord = false;

// Restores the previous value: a page is drawn up to three times, so a line's ink must not leak.
class ForcedScope {
 public:
  explicit ForcedScope(const uint8_t ink) : previous_(forcedLevel) { forcedLevel = ink; }
  ~ForcedScope() { forcedLevel = previous_; }
  ForcedScope(const ForcedScope&) = delete;
  ForcedScope& operator=(const ForcedScope&) = delete;

 private:
  uint8_t previous_;
};

// Marks the glyphs drawn during its lifetime as one translated (or original) word.
class WordScope {
 public:
  explicit WordScope(const bool translated) : previous_(drawingTranslatedWord) { drawingTranslatedWord = translated; }
  ~WordScope() { drawingTranslatedWord = previous_; }
  WordScope(const WordScope&) = delete;
  WordScope& operator=(const WordScope&) = delete;

 private:
  bool previous_;
};

}  // namespace linguaInk
