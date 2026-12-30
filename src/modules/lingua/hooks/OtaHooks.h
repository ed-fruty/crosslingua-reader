#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>

#include "network/OtaVersion.h"

// CrossLingua's own release feed, asset names and version order for OtaUpdater.
namespace crosslingua_ota {

inline constexpr char LATEST_RELEASE_URL[] = "https://api.github.com/repos/ed-fruty/crosslingua-reader/releases/latest";

// crosslingua-<version><suffix>.bin. <version> is the tag without its leading "v" and without its
// "+crosspoint.*" metadata, because GitHub rewrites "+" in asset names.
inline void assetName(char* out, const size_t size, const char* tag, const char* suffix) {
  if (*tag == 'v' || *tag == 'V') tag++;
  snprintf(out, size, "crosslingua-%.*s%s.bin", static_cast<int>(strcspn(tag, "+")), tag, suffix);
}

// Orders "<fork version>[-pre-release]+crosspoint.<upstream version>" by upstream's rules: the fork
// version first, then the upstream base (0.0.0 when missing).
inline bool isNewerThan(const char* candidate, const char* current) {
  if (*candidate == 'v' || *candidate == 'V') candidate++;
  if (*current == 'v' || *current == 'V') current++;
  if (ota_version::isNewerThan(candidate, current)) return true;
  if (ota_version::isNewerThan(current, candidate)) return false;
  const auto base = [](const char* version) {
    const char* metadata = strstr(version, "+crosspoint.");
    return metadata ? metadata + strlen("+crosspoint.") : "0.0.0";
  };
  return ota_version::isNewerThan(base(candidate), base(current));
}

}  // namespace crosslingua_ota
