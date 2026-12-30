#pragma once

// Upstream's fixture storage plus mkdir(), which Section calls.
#include_next <HalStorage.h>
#include <sys/stat.h>

class LinguaTestStorage : public HalStorage {
 public:
  static LinguaTestStorage& getInstance() { return static_cast<LinguaTestStorage&>(HalStorage::getInstance()); }
  bool mkdir(const char* path) { return ::mkdir(path, 0755) == 0; }
};

#undef Storage
#define Storage LinguaTestStorage::getInstance()
