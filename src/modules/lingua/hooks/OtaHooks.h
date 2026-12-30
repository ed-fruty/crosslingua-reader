#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>

// CrossLingua's own release feed, asset names and version order for OtaUpdater.
namespace crosslingua_ota {

inline constexpr char LATEST_RELEASE_URL[] = "https://api.github.com/repos/ed-fruty/crosslingua-reader/releases/latest";

// crosslingua-<version><suffix>.bin. <version> is the tag without its leading "v" and without its
// "+crosspoint.*" metadata, because GitHub rewrites "+" in asset names.
inline void assetName(char* out, const size_t size, const char* tag, const char* suffix) {
  if (*tag == 'v' || *tag == 'V') tag++;
  snprintf(out, size, "crosslingua-%.*s%s.bin", static_cast<int>(strcspn(tag, "+")), tag, suffix);
}

// Orders "<fork version>[-rc...]+crosspoint.<upstream version>": the fork version first, then the
// upstream base (0.0.0 when missing). With both equal, any release is newer than an -rc build.
inline bool isNewerThan(const char* candidate, const char* current) {
  const auto parse = [](const char* text, unsigned (&parts)[6]) {
    if (*text == 'v' || *text == 'V') text++;
    if (sscanf(text, "%u.%u.%u", &parts[0], &parts[1], &parts[2]) != 3) return false;
    if (const char* base = strstr(text, "+crosspoint.")) {
      sscanf(base + strlen("+crosspoint."), "%u.%u.%u", &parts[3], &parts[4], &parts[5]);
    }
    return true;
  };
  unsigned cand[6] = {};
  unsigned cur[6] = {};
  if (!parse(candidate, cand) || !parse(current, cur)) return false;
  for (int i = 0; i < 6; ++i) {
    if (cand[i] != cur[i]) return cand[i] > cur[i];
  }
  return strstr(current, "-rc") != nullptr;
}

}  // namespace crosslingua_ota
