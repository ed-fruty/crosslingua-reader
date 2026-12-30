// CrossLingua fork tests: visible-text offsets of a translated `.translated.html` sidecar.
//
// Progress, bookmarks, clippings and KOReader sync store visible-text offsets of the chapter's
// ORIGINAL text. A v2 sidecar (TranslationHtmlRewriter) must therefore produce exactly the offsets the
// chapter's own XHTML produces for every original word and page, while a book's OWN embedded
// translations (no data-translation attribute) keep counting as text.
#include <Epub/Page.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Print.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "Epub/parsers/ChapterHtmlSlimParser.h"
#include "modules/lingua/modes/common/PageTextJoiner.h"
#include "modules/lingua/modes/interlinear/InterlinearPairing.h"
#include "modules/lingua/parsers/TranslationHtmlRewriter.h"
#include "modules/lingua/parsers/TranslationPairWalker.h"
#include "modules/lingua/reader/PositionPin.h"

namespace {

struct StringPrint final : Print {
  std::string out;
  size_t write(const uint8_t b) override {
    out.push_back(static_cast<char>(b));
    return 1;
  }
  size_t write(const uint8_t* data, const size_t length) override {
    out.append(reinterpret_cast<const char*>(data), length);
    return length;
  }
};

struct WordRec {
  std::string text;
  bool translated;
  uint32_t start;
  uint32_t end;
  bool operator==(const WordRec& o) const {
    return text == o.text && translated == o.translated && start == o.start && end == o.end;
  }
};

void PrintTo(const WordRec& w, std::ostream* os) {
  *os << "{" << w.text << (w.translated ? " T" : "") << " [" << w.start << "," << w.end << ")}";
}

struct Parsed {
  std::vector<std::unique_ptr<Page>> pages;
  std::vector<uint32_t> pageOffsets;
  uint16_t lastParagraphIndex = 0;
  uint16_t lastListItemIndex = 0;

  std::vector<WordRec> words() const {
    std::vector<WordRec> out;
    for (const auto& page : pages) {
      for (const auto& el : page->elements) {
        if (el->getTag() != TAG_PageLine) continue;
        const TextBlock& b = *static_cast<const PageLine&>(*el).getBlock();
        for (uint16_t i = 0; i < b.wordCount(); i++) {
          out.push_back(
              {b.wordText(i), b.linguaWordTranslated(i), b.wordSourceRange(i).start, b.wordSourceRange(i).end});
        }
      }
    }
    return out;
  }
  std::vector<WordRec> originalWords() const {
    std::vector<WordRec> out;
    for (auto& w : words()) {
      if (!w.translated) out.push_back(w);
    }
    return out;
  }
};

std::string tmpPath(const char* tag) {
  std::string name = ::testing::UnitTest::GetInstance()->current_test_info()->name();
  for (char& c : name) {
    if (c == '/') c = '_';  // parameterized test names carry a '/'
  }
  return std::string("/tmp/crosspoint_lingua_sidecar_") + tag + "_" + name + ".xhtml";
}

void writeFile(const std::string& path, const std::string& content) {
  std::ofstream(path, std::ios::binary) << content;
}

std::string rewrite(const std::string& source) {
  TranslationHtmlRewriter rewriter;
  rewriter.setBookPrimaryLang("en");
  StringPrint out;
  volatile bool cancelled = false;
  const auto result = rewriter.rewrite(source.data(), source.size(), out, "en", "uk", 0, "", &cancelled);
  EXPECT_FALSE(result.cancelled);
  EXPECT_FALSE(result.abortedOnErrors);
  return out.out;
}

// `sidecar`: the file is our `.translated.html` (Section tells the parser so).
Parsed parse(const std::string& path, const LinguaLayout layout, const bool sidecar = false,
             const char* bookLang = "en", const InterlinearPairFn pairFn = nullptr) {
  Parsed parsed;
  GfxRenderer renderer;
  CssParser cssParser{"/tmp"};
  ChapterHtmlSlimParser parser{nullptr,
                               path,
                               renderer,
                               0,
                               1.0f,
                               false,
                               0,
                               static_cast<uint16_t>(renderer.getScreenWidth()),
                               static_cast<uint16_t>(renderer.getScreenHeight()),
                               false,
                               false,
                               [&parsed](std::unique_ptr<Page> page, const uint16_t paragraphIndex,
                                         const uint16_t listItemIndex, const uint32_t visibleOffset) {
                                 parsed.pages.push_back(std::move(page));
                                 parsed.pageOffsets.push_back(visibleOffset);
                                 parsed.lastParagraphIndex = paragraphIndex;
                                 parsed.lastListItemIndex = listItemIndex;
                               },
                               true,
                               "",
                               "",
                               0,
                               {},
                               nullptr,
                               &cssParser};
  parser.setLingua(
      {.layout = layout, .bookPrimaryLang = bookLang, .interlinearPairFn = pairFn, .translatedSidecar = sidecar});
  EXPECT_TRUE(parser.beginParse());
  for (int guard = 0; guard < 100000; guard++) {
    const auto status = parser.parseStep();
    EXPECT_NE(status, ChapterHtmlSlimParser::ParseStatus::Error);
    if (status != ChapterHtmlSlimParser::ParseStatus::More) break;
  }
  parser.finishParse();
  return parsed;
}

std::string rewrite(const std::string& source, const char* bookLang) {
  TranslationHtmlRewriter rewriter;
  rewriter.setBookPrimaryLang(bookLang);
  StringPrint out;
  volatile bool cancelled = false;
  rewriter.rewrite(source.data(), source.size(), out, "en", "uk", 0, "", &cancelled);
  return out.out;
}

// A chapter long enough to span several pages, with inline markup, a list and pretty-printing
// whitespace between blocks -- every place the old rewriter added or dropped characters.
std::string chapter(const bool withEmbeddedTranslation) {
  std::string body;
  for (int i = 0; i < 90; i++) {
    const std::string n = std::to_string(i);
    body += "\n  <p>Paragraph " + n + " was one fine day, a <b>well-known</b> fact.</p>";
    if (withEmbeddedTranslation && i % 3 == 0) body += "\n  <p lang=\"de\">Absatz " + n + " alt.</p>";
    if (i % 5 == 0) body += "\n  <ul>\n    <li>Item " + n + "a</li>\n    <li>Item " + n + "b</li>\n  </ul>";
  }
  return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html xmlns=\"http://www.w3.org/1999/xhtml\">"
         "<head><title>T</title></head>\n<body>" +
         body + "\n</body></html>\n";
}

class SidecarOffsetsTest : public ::testing::TestWithParam<bool> {
 protected:
  std::string originalPath = tmpPath("orig");
  std::string sidecarPath = tmpPath("v2");
  std::string sidecar;

  void SetUp() override {
    const std::string source = chapter(GetParam());
    writeFile(originalPath, source);
    sidecar = rewrite(source);
    writeFile(sidecarPath, sidecar);
  }
  void TearDown() override {
    std::remove(originalPath.c_str());
    std::remove(sidecarPath.c_str());
  }
};

// The rewriter stamps the format, keeps an existing translation hidden, and adds no whitespace.
TEST_P(SidecarOffsetsTest, RewriterWritesFormatTwo) {
  EXPECT_NE(sidecar.find("data-translation=\"true\""), std::string::npos);
  EXPECT_EQ(sidecar.find("</p>\n<p lang=\"uk\""), std::string::npos);
  if (GetParam()) {
    EXPECT_NE(sidecar.find("<p lang=\"de\" hidden=\"hidden\">Absatz 0 alt.</p>"), std::string::npos);
  }
}

// Every original word keeps exactly its original source range, and the XPath paragraph / list-item
// counts (KOReader sync) match the chapter's own XHTML.
TEST_P(SidecarOffsetsTest, OriginalWordsKeepTheirOffsets) {
  const Parsed original = parse(originalPath, LinguaLayout::Both);
  const Parsed translated = parse(sidecarPath, LinguaLayout::Both, true);
  const auto originalWords = original.originalWords();
  ASSERT_GT(originalWords.size(), 100u);
  EXPECT_EQ(translated.originalWords(), originalWords);
  EXPECT_EQ(translated.lastParagraphIndex, original.lastParagraphIndex);
  EXPECT_EQ(translated.lastListItemIndex, original.lastListItemIndex);

  // The inserted translation has no position in the original.
  size_t translatedWords = 0;
  for (const auto& w : translated.words()) {
    if (!w.translated) continue;
    translatedWords++;
    EXPECT_EQ(w.start, UINT32_MAX) << w.text;
  }
  EXPECT_GT(translatedWords, 0u);
}

// With the translation filtered out the sidecar lays out exactly the original's pages, so the page
// LUT -- what progress and sync store -- is identical.
TEST_P(SidecarOffsetsTest, OriginalOnlyPagesHaveTheOriginalLut) {
  const Parsed original = parse(originalPath, LinguaLayout::OriginalOnly);
  const Parsed translated = parse(sidecarPath, LinguaLayout::OriginalOnly, true);
  ASSERT_GT(original.pageOffsets.size(), 2u);
  EXPECT_EQ(translated.pageOffsets, original.pageOffsets);
}

// A clipping anchored on the untranslated chapter highlights the same word after translation.
TEST_P(SidecarOffsetsTest, ClippingSurvivesTranslation) {
  const Parsed original = parse(originalPath, LinguaLayout::Both);
  const Parsed translated = parse(sidecarPath, LinguaLayout::Both, true);
  WordRec clip{};
  bool found = false;
  for (const auto& w : original.originalWords()) {
    if (w.text == "fine" && found) {  // the second paragraph's "fine"
      clip = w;
      break;
    }
    if (w.text == "fine") found = true;
  }
  ASSERT_NE(clip.start, 0u);
  // ClippingStore's range rule: overlapping, known source range.
  std::vector<WordRec> hits;
  for (const auto& w : translated.words()) {
    if (w.start != UINT32_MAX && w.end > clip.start && w.start < clip.end) hits.push_back(w);
  }
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_EQ(hits[0], clip);
}

// Tooltip / Page Translation match original page text against the sidecar's pairs. Joined from the
// v2 sidecar's own pages, every paragraph finds its NEW translation -- never the hidden old one.
TEST_P(SidecarOffsetsTest, PairWalkerMatchesV2Pages) {
  const Parsed translated = parse(sidecarPath, LinguaLayout::OriginalOnly, true);
  std::vector<std::string> visible;
  int16_t lastIdx = -1;
  lingua::PageTextJoiner joiner;
  for (const auto& el : translated.pages.front()->elements) {
    if (el->getTag() != TAG_PageLine) continue;
    const auto& line = static_cast<const PageLine&>(*el);
    if (visible.empty() || line.paragraphIdx != lastIdx) {
      visible.emplace_back();
      joiner.reset();
      lastIdx = line.paragraphIdx;
    }
    for (uint16_t i = 0; i < line.getBlock()->wordCount(); i++) joiner.append(visible.back(), *line.getBlock(), i);
  }
  ASSERT_GE(visible.size(), 2u);
  std::vector<lingua::PageMatch> matches(visible.size());
  ASSERT_TRUE(
      lingua::matchPageParagraphs(sidecarPath, "en", visible.data(), static_cast<int>(visible.size()), matches.data()));
  EXPECT_TRUE(matches[0].matched);
  EXPECT_EQ(matches[0].translation.rfind("UK:Paragraph 0 was one fine day", 0), 0u) << matches[0].translation;
  for (const auto& m : matches) EXPECT_EQ(m.translation.find("Absatz"), std::string::npos);
}

INSTANTIATE_TEST_SUITE_P(EmbeddedTranslation, SidecarOffsetsTest, ::testing::Bool());

}  // namespace

namespace {

// A long inserted translation spans pages that all start at the offset it was inserted at.
TEST(SidecarTiesTest, LongTranslationPagesShareAStartOffset) {
  std::string body = "<p>Short original.</p>";
  std::string longText;
  for (int i = 0; i < 200; i++) longText += "word" + std::to_string(i) + " ";
  body += "<p>" + longText + "</p><p>Tail original.</p>";
  const std::string source = "<html><head><title>T</title></head><body>" + body + "</body></html>";
  const std::string path = tmpPath("ties");
  writeFile(path, rewrite(source));
  const Parsed parsed = parse(path, LinguaLayout::TranslationOnly, true);
  std::remove(path.c_str());
  ASSERT_GE(parsed.pageOffsets.size(), 3u);
  // Translation-only pages of the two inserted translations: the long one spans several pages,
  // all starting at the same original-text offset.
  size_t tied = 0;
  for (size_t i = 1; i < parsed.pageOffsets.size(); i++) {
    if (parsed.pageOffsets[i] == parsed.pageOffsets[i - 1]) tied++;
  }
  EXPECT_GE(tied, 1u);
  // (Section's lookup resolves such a tie; see test/lingua_section.)
}

// A CDATA section outside any block stays CDATA: its text is not escaped, so the parser counts the
// same characters as in the original.
TEST(SidecarRewriterTest, CdataOutsideBlocksStaysLiteral) {
  const std::string source =
      "<html><head><title>T</title></head><body><div><![CDATA[a < b & c]]></div><p>One.</p></body></html>";
  const std::string out = rewrite(source);
  EXPECT_NE(out.find("<![CDATA[a < b & c]]>"), std::string::npos) << out;
  const std::string origPath = tmpPath("cdata_orig");
  const std::string sidecarPath = tmpPath("cdata_v2");
  writeFile(origPath, source);
  writeFile(sidecarPath, out);
  const Parsed original = parse(origPath, LinguaLayout::Both);
  const Parsed translated = parse(sidecarPath, LinguaLayout::Both, true);
  std::remove(origPath.c_str());
  std::remove(sidecarPath.c_str());
  EXPECT_EQ(translated.originalWords(), original.originalWords());
}

// A block tagged with the book's OWN language is original text: translated, not hidden. Only a
// differing language marks an existing translation.
TEST(SidecarRewriterTest, OwnLanguageBlocksAreNotExistingTranslations) {
  const std::string source =
      "<html><head><title>T</title></head><body><p xml:lang=\"en\">Own.</p><p lang=\"de\">Fremd.</p></body></html>";
  const std::string out = rewrite(source, "en");
  EXPECT_NE(out.find("<p xml:lang=\"en\">Own.</p><p lang=\"uk\""), std::string::npos) << out;
  EXPECT_NE(out.find("<p lang=\"de\" hidden=\"hidden\">Fremd.</p>"), std::string::npos) << out;
  // Unknown book language keeps the conservative rule: any lang= block is an existing translation.
  const std::string unknown = rewrite(source, "");
  EXPECT_NE(unknown.find("<p xml:lang=\"en\" hidden=\"hidden\">Own.</p>"), std::string::npos) << unknown;
}

}  // namespace

namespace {

// A Calibre-style bilingual book (no sidecar): its embedded translations carry no data-translation
// attribute, so they count as text exactly as before -- KOReader resolves XPath on this same file.
TEST(SidecarEmbeddedTranslationTest, EmbeddedTranslationsKeepCounting) {
  const std::string withTranslation =
      "<html><head><title>T</title></head><body><p>One two.</p><p lang=\"de\" dir=\"auto\">Eins zwei.</p>"
      "<p>Three.</p></body></html>";
  const std::string path = tmpPath("calibre");
  writeFile(path, withTranslation);
  const Parsed parsed = parse(path, LinguaLayout::Both);
  std::remove(path.c_str());
  const auto words = parsed.words();
  ASSERT_EQ(words.size(), 5u);
  // "One two." = [0,3) [4,8); "Eins zwei." = [8,12) [13,18), translated and ranged; "Three." after it.
  EXPECT_TRUE(words[2].translated);
  EXPECT_EQ(words[2].start, 8u);
  EXPECT_EQ(words[3].end, 18u);
  EXPECT_EQ(words[4].text, "Three.");
  EXPECT_EQ(words[4].start, 18u);
}

}  // namespace

namespace {

// Ordered lists: an inserted translation item repeats its original's number, and the originals keep
// 1, 2, 3 -- not 1, 3, 5.
TEST(SidecarListTest, InsertedItemsDoNotAdvanceTheOrderedCounter) {
  const std::string source =
      "<html><head><title>T</title></head><body><ol><li>Alpha.</li><li>Beta.</li><li>Gamma.</li></ol></body></html>";
  const std::string path = tmpPath("ol");
  writeFile(path, rewrite(source));
  const Parsed parsed = parse(path, LinguaLayout::Both, true);
  std::remove(path.c_str());
  std::vector<std::string> markers;
  for (const auto& w : parsed.words()) {
    if (!w.text.empty() && w.text.back() == '.' && w.text.size() <= 3 &&
        isdigit(static_cast<unsigned char>(w.text[0]))) {
      markers.push_back(w.text + (w.translated ? "T" : ""));
    }
  }
  EXPECT_EQ(markers, (std::vector<std::string>{"1.", "1.T", "2.", "2.T", "3.", "3.T"}));
}

// Inserted words lose their source range whatever their language -- here the book's language is
// the translation's, so they are not flagged translated -- and originals keep theirs.
TEST(SidecarInsertedTest, InsertedWordsHaveNoRangeEvenInTheBookLanguage) {
  const std::string source = chapter(false);
  const std::string origPath = tmpPath("same_orig");
  const std::string sidecarPath = tmpPath("same_v2");
  writeFile(origPath, source);
  writeFile(sidecarPath, rewrite(source));
  const Parsed original = parse(origPath, LinguaLayout::Both, false, "uk");
  const Parsed translated = parse(sidecarPath, LinguaLayout::Both, true, "uk");
  std::remove(origPath.c_str());
  std::remove(sidecarPath.c_str());
  size_t inserted = 0;
  std::vector<WordRec> kept;
  for (const auto& w : translated.words()) {
    EXPECT_FALSE(w.translated);
    if (w.text.rfind("UK:", 0) == 0 || (w.start == UINT32_MAX)) {
      inserted += w.start == UINT32_MAX;
      continue;
    }
    kept.push_back(w);
  }
  EXPECT_GT(inserted, 100u);
  for (const auto& w : translated.words()) {
    if (w.text.rfind("UK:", 0) == 0) EXPECT_EQ(w.start, UINT32_MAX) << w.text;
  }
  EXPECT_EQ(kept, original.words());
}

// The rule applies to our sidecar only: a book whose own XHTML carries data-translation="true" is
// counted exactly as KOReader counts it.
TEST(SidecarInsertedTest, BookXhtmlWithTheAttributeIsCountedAsText) {
  const std::string source =
      "<html><head><title>T</title></head><body><p>One.</p><p data-translation=\"true\">Two.</p>"
      "<p>Three.</p></body></html>";
  const std::string path = tmpPath("own_attr");
  writeFile(path, source);
  const Parsed parsed = parse(path, LinguaLayout::Both);
  std::remove(path.c_str());
  const auto words = parsed.words();
  ASSERT_EQ(words.size(), 3u);
  EXPECT_EQ(words[1].start, 4u);
  EXPECT_EQ(words[2].start, 8u);
}

// Reading position across Lingua layouts, with the translation in a sidecar (true) or in the book (false).
class ModeSwitchTest : public ::testing::TestWithParam<bool> {
 protected:
  static constexpr LinguaLayout LAYOUTS[] = {LinguaLayout::Both, LinguaLayout::OriginalOnly,
                                             LinguaLayout::TranslationOnly, LinguaLayout::SideBySide,
                                             LinguaLayout::Interlinear};

  Parsed layOut(const LinguaLayout layout, const int longParagraph) const {
    std::string body;
    for (int i = 0; i < 40; i++) {
      const std::string n = std::to_string(i);
      std::string original, translation;
      // Past the parser's 750-word limit the translation cannot be paired with its original.
      const int sentences = i == longParagraph ? 90 : 2 + (i * 7) % 11;
      for (int k = 0; k < sentences; k++) {
        original += "Sentence " + n + " number " + std::to_string(k) + " tells about a quiet river and the house. ";
        translation += "Rechennia " + n + " nomer " + std::to_string(k) + " rozpovidaie pro tykhu richku ta dim. ";
      }
      if (i % 9 == 0) body += "<h2>Heading " + n + "</h2>\n";
      body += "<p>" + original + "</p>\n";
      if (i % 5 != 4) {
        body +=
            std::string("<p lang=\"uk\"") + (GetParam() ? " data-translation=\"true\">" : ">") + translation + "</p>\n";
      }
    }
    const std::string path = tmpPath("modes");
    writeFile(path, "<html><head><title>T</title></head><body>" + body + "</body></html>");
    return parse(path, layout, GetParam(), "en", &interlinearPairSentences);
  }

  // Section::getPageForVisibleTextOffset(): the last page that starts at or before the offset.
  static int pageAt(const std::vector<uint32_t>& starts, const uint32_t offset) {
    return static_cast<int>(std::upper_bound(starts.begin(), starts.end(), offset) - starts.begin()) - 1;
  }
};

TEST_P(ModeSwitchTest, PagesHoldTheTextTheyAreMarkedWith) {
  for (const LinguaLayout layout : LAYOUTS) {
    SCOPED_TRACE(static_cast<int>(layout));
    const Parsed parsed = layOut(layout, 12);
    ASSERT_GT(parsed.pages.size(), 5u);
    ASSERT_TRUE(std::is_sorted(parsed.pageOffsets.begin(), parsed.pageOffsets.end()));
    for (size_t i = 0; i < parsed.pages.size(); i++) {
      for (const auto& el : parsed.pages[i]->elements) {
        if (el->getTag() != TAG_PageLine) continue;
        const auto& line = static_cast<const PageLine&>(*el);
        const TextBlock& block = *line.getBlock();
        if (line.fontRole != LineFontRole::Body || block.wordCount() == 0 || block.linguaWordTranslated(0)) continue;
        EXPECT_GE(block.wordSourceRange(0).start, parsed.pageOffsets[i]) << "page " << i;
        if (i + 1 < parsed.pages.size()) {
          EXPECT_LT(block.wordSourceRange(0).start, parsed.pageOffsets[i + 1]) << "page " << i;
        }
      }
    }
  }
}

TEST_P(ModeSwitchTest, SwitchingBackAndForthReturnsToTheSamePage) {
  std::vector<std::vector<uint32_t>> starts;
  for (const LinguaLayout layout : LAYOUTS) starts.push_back(layOut(layout, -1).pageOffsets);
  for (size_t from = 0; from < starts.size(); from++) {
    for (size_t to = 0; to < starts.size(); to++) {
      for (int page = 0; page < static_cast<int>(starts[from].size()); page++) {
        // Pages that start on the same offset cannot be told apart by it.
        if (pageAt(starts[from], starts[from][page]) != page) continue;
        lingua::PositionPin pin;
        int shown = page;
        for (const size_t layout : {to, from, to, from}) {
          const auto& left = starts[layout == to ? from : to];
          const auto offset = pin.positionOf(0, shown, left[shown]);
          ASSERT_TRUE(offset.has_value());
          shown = pageAt(starts[layout], *offset);
          pin.set(0, shown, offset);
        }
        EXPECT_EQ(shown, page) << "layout " << from << " via " << to;
      }
    }
  }
}

TEST(PositionPinTest, TurningThePageDropsThePin) {
  lingua::PositionPin pin;
  pin.set(3, 7, 500);
  EXPECT_EQ(pin.positionOf(3, 7, 420), 500u);
  EXPECT_EQ(pin.positionOf(3, 8, 610), 610u);
  EXPECT_EQ(pin.positionOf(4, 7, 90), 90u);
}

INSTANTIATE_TEST_SUITE_P(TranslationInSidecar, ModeSwitchTest, ::testing::Bool());

}  // namespace
