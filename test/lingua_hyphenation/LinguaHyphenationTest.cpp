// Which language's rules a word is hyphenated with (hooks/HyphenationHooks.h).
#include <Epub/hyphenation/Hyphenator.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "modules/lingua/hooks/HyphenationHooks.h"

namespace {

std::vector<size_t> breaksOf(const std::string& word, const bool translated = false) {
  const linguaHyphenation::WordScope scope(translated);
  std::vector<size_t> offsets;
  for (const auto& info : Hyphenator::breakOffsets(word, /*includeFallback=*/false)) {
    offsets.push_back(info.byteOffset);
  }
  return offsets;
}

std::vector<size_t> breaksIn(const char* lang, const std::string& word) {
  Hyphenator::setPreferredLanguage(lang);
  return breaksOf(word);
}

}  // namespace

class LanguageDetection : public ::testing::Test {
 protected:
  void SetUp() override { linguaHyphenation::translatedLanguage.clear(); }
  void TearDown() override { Hyphenator::setPreferredLanguage(""); }
};

TEST_F(LanguageDetection, MislabelledBookUsesDetectedLanguage) {
  // The two rule sets split this word differently, so it shows which one is active.
  const std::string probe = "сестра";
  const auto russian = breaksIn("ru", probe);
  const auto ukrainian = breaksIn("uk", probe);
  ASSERT_FALSE(russian.empty());
  ASSERT_FALSE(ukrainian.empty());
  ASSERT_NE(russian, ukrainian);

  for (const char* lang : {"en", "en-US", "", "und"}) {
    SCOPED_TRACE(lang);
    EXPECT_TRUE(breaksIn(lang, probe).empty()) << "nothing detected yet";
    breaksOf("Їхній");
    EXPECT_EQ(breaksOf(probe), ukrainian);
    breaksOf("Этот");
    EXPECT_EQ(breaksOf(probe), russian);
  }
}

TEST_F(LanguageDetection, LeavesValidLanguagesAlone) {
  // Bulgarian has no rules here; Russian ones would be wrong.
  EXPECT_TRUE(breaksIn("bg", "възможно").empty());
  EXPECT_TRUE(breaksIn("en", "възможно").empty());
  EXPECT_FALSE(breaksIn("en", "hyphenation").empty());
  EXPECT_TRUE(breaksIn("", "hyphenation").empty());

  const auto ukrainian = breaksIn("uk", "сестра");
  breaksOf("Этот");
  EXPECT_EQ(breaksOf("сестра"), ukrainian);

  // A mixed-script word keeps the breaks of its Latin part.
  const auto latin = breaksIn("en", "hyphenation");
  const auto mixed = breaksIn("en", "hyphenation-слово");
  EXPECT_TRUE(std::includes(mixed.begin(), mixed.end(), latin.begin(), latin.end()));

  // A translated block names its own language, so it is never guessed.
  Hyphenator::setPreferredLanguage("en");
  EXPECT_TRUE(breaksOf("выражение", /*translated=*/true).empty());
}
