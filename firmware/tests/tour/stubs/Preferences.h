#pragma once
#include <cstddef>
#include <cstring>
inline int tableWrites = 0, settingsWrites = 0;
struct Preferences {
  void begin(const char *, bool) {}
  size_t getBytes(const char *, void *, size_t) { return 0; }
  size_t putBytes(const char *key, const void *, size_t n) {
    if (!strcmp(key, "table")) ++tableWrites; else ++settingsWrites;
    return n;
  }
};
