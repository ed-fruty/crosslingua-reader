#pragma once

#include <string>
#include <vector>

class LanguageHyphenator;
struct CodepointInfo;

// Lingua: which hyphenation rules a word uses. Upstream's Hyphenator has one language per book; a
// bilingual book needs two, and a book with a missing or wrong language needs the one its text shows.
namespace linguaHyphenation {

// Language tag of the translated blocks being laid out ("" = none).
inline std::string translatedLanguage;
inline bool translatedWord = false;

// Marks the words hyphenated during its lifetime as translated (or original) text.
class WordScope {
 public:
  explicit WordScope(const bool translated) : previous_(translatedWord) { translatedWord = translated; }
  ~WordScope() { translatedWord = previous_; }
  WordScope(const WordScope&) = delete;
  WordScope& operator=(const WordScope&) = delete;

 private:
  bool previous_;
};

// The book's declared language changed or its section is laid out anew: forget the detected one.
void onBookLanguage(const std::string& lang);

// Rules for this word, given the ones of the book's declared language (nullptr = none built in):
//   - a translated word uses translatedLanguage, or the book's rules when that has none;
//   - a word the book's rules cannot read (a Russian book labelled "en", or one with no language) uses
//     the language detected from its distinctive letters. Until such a letter has been seen, the word
//     stays unhyphenated. A declared language without built-in rules is trusted and never guessed.
const LanguageHyphenator* select(const std::vector<CodepointInfo>& cps, const LanguageHyphenator* bookHyphenator);

}  // namespace linguaHyphenation
