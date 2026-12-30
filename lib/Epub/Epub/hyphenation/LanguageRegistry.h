#pragma once

#include <cstddef>
#include <string>

#include "LanguageHyphenator.h"

struct LanguageEntry {
  const char* cliName;
  const char* primaryTag;
  const LanguageHyphenator* hyphenator;
  // Letters, in both cases, that identify the language in text; empty when none do.
  const char32_t* distinctiveLetters = U"";
};

struct LanguageEntryView {
  const LanguageEntry* data;
  size_t size;

  const LanguageEntry* begin() const { return data; }
  const LanguageEntry* end() const { return data + size; }
};

// Returns the Liang-backed hyphenator for a given primary language tag (e.g., "en", "fr").
const LanguageHyphenator* getLanguageHyphenatorForPrimaryTag(const std::string& primaryTag);

// Returns the hyphenator of the language that lists `cp` as a distinctive letter, or nullptr.
const LanguageHyphenator* getLanguageHyphenatorForLetter(uint32_t cp);

// Exposes the list of supported languages primarily for tooling/tests.
LanguageEntryView getLanguageEntries();
