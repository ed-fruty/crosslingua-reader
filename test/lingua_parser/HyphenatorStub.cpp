#include "HyphenatorStub.h"

std::vector<Hyphenator::BreakInfo> (*gTestBreakOffsets)(const std::string&, bool) = nullptr;

std::vector<Hyphenator::BreakInfo> Hyphenator::breakOffsets(const std::string& word, const bool) {
  return gTestBreakOffsets ? gTestBreakOffsets(word, linguaHyphenation::translatedWord)
                           : std::vector<Hyphenator::BreakInfo>{};
}
