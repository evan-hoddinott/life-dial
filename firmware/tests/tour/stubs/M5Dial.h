#pragma once
#include "Arduino.h"
namespace lgfx {
struct touch_point_t { int x, y, size, id; };
using swap565_t = uint16_t;
namespace i2c {
struct Error { bool has_error() { return true; } };
inline Error transactionWriteRead(int, int, uint8_t *, int, uint8_t *, int, uint32_t) { return {}; }
inline void init(int, int, int) {}
}
}
struct Config { bool internal_spk; };
[[maybe_unused]] inline struct { Config config() { return {}; } } M5;
inline struct {
  void begin(Config, bool, bool) {}
  struct {
    void convertRawXY(lgfx::touch_point_t *, int) {}
    void setBrightness(int) {}
    void startWrite() {}
    void pushImageDMA(int, int, int, int, const lgfx::swap565_t *) {}
    void waitDMA() {}
    void endWrite() {}
  } Display;
} M5Dial;
