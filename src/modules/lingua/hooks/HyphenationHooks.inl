// Definitions for hooks/HyphenationHooks.h. Included once, at the end of Hyphenator.cpp: it uses the
// language lookup that is private to that file.

namespace linguaHyphenation {
namespace {

// Letters, in both cases, that identify a language in text. A language is detected only when listed
// here. Letters shared with another language do not belong: Bulgarian also has "ъ".
struct DistinctiveLetters {
  const char* language;
  const char32_t* letters;
};
constexpr DistinctiveLetters DISTINCTIVE_LETTERS[] = {
    {"ru", U"ыЫэЭёЁ"},
    {"uk", U"іІїЇєЄґҐ"},
};

const LanguageHyphenator* detected = nullptr;
bool bookLanguageUnknown = true;

const LanguageHyphenator* hyphenatorForLetter(const uint32_t cp) {
  for (const auto& entry : DISTINCTIVE_LETTERS) {
    if (std::u32string_view(entry.letters).find(cp) != std::u32string_view::npos) {
      return hyphenatorForLanguage(entry.language);
    }
  }
  return nullptr;
}

// True when the word has letters and none of them belong to the hyphenator's script.
bool isForeignWord(const std::vector<CodepointInfo>& cps, const LanguageHyphenator* hyphenator) {
  bool hasLetters = false;
  for (const auto& cp : cps) {
    if (!isAlphabetic(cp.value)) continue;
    if (hyphenator && hyphenator->isLetter(cp.value)) return false;
    hasLetters = true;
  }
  return hasLetters;
}

}  // namespace

void onBookLanguage(const std::string& lang) {
  bookLanguageUnknown = lang.empty() || lang == "und";
  detected = nullptr;
}

const LanguageHyphenator* select(const std::vector<CodepointInfo>& cps, const LanguageHyphenator* bookHyphenator) {
  if (translatedWord) {
    // Resolved again only when a block switches the language.
    static std::string resolvedLanguage;
    static const LanguageHyphenator* resolved = nullptr;
    if (resolvedLanguage != translatedLanguage) {
      resolvedLanguage = translatedLanguage;
      resolved = hyphenatorForLanguage(translatedLanguage);
    }
    return resolved ? resolved : bookHyphenator;
  }
  if ((bookHyphenator || bookLanguageUnknown) && isForeignWord(cps, bookHyphenator)) {
    for (const auto& cp : cps) {
      if (const auto* match = hyphenatorForLetter(cp.value)) {
        detected = match;
        break;
      }
    }
    if (detected) return detected;
  }
  return bookHyphenator;
}

}  // namespace linguaHyphenation
