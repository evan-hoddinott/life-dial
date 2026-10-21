#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <string>
using std::min;
using std::max;
template<class T> T constrain(T v, T a, T b) { return min(b, max(a, v)); }
inline uint32_t hostTime = 100;
inline uint32_t millis() { return hostTime; }
inline uint32_t micros() { return hostTime * 1000; }
inline uint32_t esp_random() { return 7; }
constexpr int LOW = 0, INPUT_PULLUP = 2;
inline int digitalRead(int) { return 1; }
inline void pinMode(int, int) {}
struct SerialStub {
  std::string input, output;
  void begin(int) {}
  void setTxTimeoutMs(int) {}
  int available() { return input.size(); }
  char read() { char c = input[0]; input.erase(0, 1); return c; }
  void print(const char *s) { output += s; }
  void println(const char *s) { output += s; output += '\n'; }
  void flush() {}
  void write(const uint8_t *, size_t) {}
  template<class... T> void printf(const char *fmt, T... args) {
    char b[2048]; snprintf(b, sizeof b, fmt, args...); output += b;
  }
};
inline SerialStub Serial;
