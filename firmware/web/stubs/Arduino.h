// Arduino core, as far as the firmware uses it, on top of the browser.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <string>
#include <emscripten.h>
#include "web.h"
using std::min;
using std::max;
template<class T> T constrain(T v, T a, T b) { return min(b, max(a, v)); }
inline double webNow() {  // ms, monotonic, scaled by web::clockWarp
  double t = emscripten_get_now();
  if (web::clockReal < 0) web::clockReal = web::clockVirt = t;
  web::clockVirt += (t - web::clockReal) * web::clockWarp;
  web::clockReal = t;
  return web::clockVirt;
}
inline uint32_t millis() { return (uint32_t)(uint64_t)webNow(); }
inline uint32_t micros() { return (uint32_t)(uint64_t)(webNow() * 1000.0); }
inline uint32_t esp_random() { return (uint32_t)(emscripten_random() * 4294967296.0); }
constexpr int LOW = 0, HIGH = 1, INPUT_PULLUP = 2;
inline int digitalRead(int pin) {  // G42 knob press
  if (pin != 42 || !web::button) return HIGH;
  uint32_t now = millis();
  if (!web::buttonSeenAt) web::buttonSeenAt = now | 1;
  if (web::buttonReleased && now - web::buttonSeenAt >= 40) {
    web::button = web::buttonReleased = false;
    web::buttonSeenAt = 0;
    return HIGH;
  }
  return LOW;
}
inline void pinMode(int, int) {}
struct SerialStub {
  std::string input, line;
  void begin(int) {}
  void setTxTimeoutMs(int) {}
  int available() { return input.size(); }
  char read() { char c = input[0]; input.erase(0, 1); return c; }
  void print(const char *s) {
    for (; *s; ++s) {
      if (*s == '\n') {  // one line at a time to the page (feedback grabs the "state" line), else the console
        EM_ASM({ const l = UTF8ToString($0); Module.onSerial ? Module.onSerial(l) : console.log(l); }, line.c_str());
        line.clear();
      }
      else line += *s;
    }
  }
  void println(const char *s) { print(s); print("\n"); }
  void flush() {}
  void write(const uint8_t *, size_t) {}  // framebuffer dumps: the page has the canvas already
  template<class... T> void printf(const char *fmt, T... args) {
    char b[2048]; snprintf(b, sizeof b, fmt, args...); print(b);
  }
};
inline SerialStub Serial;
