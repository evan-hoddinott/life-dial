// NVS Preferences backed by localStorage (hex blobs under "lifedial.<key>").
#pragma once
#include <cstddef>
#include <cstring>

extern "C" int web_prefs_get(const char *key, void *dst, int n);  // platform.cpp
extern "C" void web_prefs_put(const char *key, const void *src, int n);

struct Preferences {
  void begin(const char *, bool) {}
  size_t getBytes(const char *key, void *dst, size_t n) { return web_prefs_get(key, dst, (int)n); }
  size_t putBytes(const char *key, const void *src, size_t n) { web_prefs_put(key, src, (int)n); return n; }
};
