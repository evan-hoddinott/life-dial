// M5Dial display and FT3267 touch, backed by the page canvas and pointer.
#pragma once
#include "Arduino.h"
namespace lgfx {
struct touch_point_t { int x, y, size, id; };
using swap565_t = uint16_t;
namespace i2c {
struct Error { bool err; bool has_error() { return err; } };
// Only the touch read goes over I2C: answer like the FT3267 (TD_STATUS, P1_XH..P1_YL).
inline Error transactionWriteRead(int, int, uint8_t *, int, uint8_t *buf, int n, uint32_t) {
  if (n < 5) return {true};
  if (web::touching && web::touchReleased && web::touchSeen) web::touching = web::touchReleased = false;
  web::touchSeen = web::touching;
  buf[0] = web::touching ? 1 : 0;
  buf[1] = (2 << 6) | ((web::touchX >> 8) & 0x0F);  // event 2 = contact
  buf[2] = web::touchX & 0xFF;
  buf[3] = (web::touchY >> 8) & 0x0F;
  buf[4] = web::touchY & 0xFF;
  return {false};
}
inline void init(int, int, int) {}
}  // namespace i2c
}  // namespace lgfx
struct Config { bool internal_spk; };
[[maybe_unused]] inline struct { Config config() { return {}; } } M5;
inline struct {
  void begin(Config, bool, bool) {}
  struct {
    void convertRawXY(lgfx::touch_point_t *, int) {}
    void setBrightness(int b) { web::brightness = b; }
    void startWrite() {}
    void pushImageDMA(int x, int y, int w, int h, const lgfx::swap565_t *src) {
      for (int r = 0; r < h; ++r) memcpy(web::screen + (y + r) * 240 + x, src + r * w, w * 2);
    }
    void waitDMA() {}
    void endWrite() {}
  } Display;
} M5Dial;
