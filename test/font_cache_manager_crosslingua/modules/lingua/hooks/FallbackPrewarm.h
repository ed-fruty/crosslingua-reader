#pragma once

// Stands in for src/modules/lingua/hooks/FallbackPrewarm.h in upstream's FontCacheManagerTest.
template <typename Decompressor, typename Family, typename Style>
void linguaPrewarmFallbackGlyphs(Decompressor&, const Family&, Style, const char*) {}
