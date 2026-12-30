#pragma once

#include <Epub/hyphenation/Hyphenator.h>

#include <string>
#include <vector>

#include "modules/lingua/hooks/HyphenationHooks.h"

// Tests set this to give the stub hyphenator real break points; the flag says whether the word is laid
// out with the translated language's rules.
extern std::vector<Hyphenator::BreakInfo> (*gTestBreakOffsets)(const std::string& word, bool translated);
