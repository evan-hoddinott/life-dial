// 120x120 indexed framebuffer, sprite drawing, and the 2x present() with
// screen shake and CRT scanlines.
#pragma once
#include <stdint.h>

namespace gfx {

constexpr int N = 120;
extern uint8_t fb[N * N];

enum : uint8_t { SHADOW = 1, OUTLINE = 2, DARK = 3, MID = 4, GRAY = 5, LIGHT = 6, PALE = 7, CREAM = 8 };
enum DigitSize { BIG, MD };

void init();
uint32_t now();
void setTime(uint32_t ms);  // shared animation clock, paused during hit-stop
void px(int x, int y, uint8_t c);
void blit(const uint8_t *src, int w, int h, int x, int y, int scale = 1, const uint8_t *remap = nullptr);
void fillCircle(int cx, int cy, int r, uint8_t c);
void circle(int cx, int cy, int r, uint8_t c);  // 1px outline
// 4bpp level map -> palette via 6 steps; accent >= 0 also draws the bezel.
void levels(const uint8_t *lv, const uint8_t *steps, int accent, bool heartbeat = false);
void icon(int id, int x, int y, int scale = 1, const uint8_t *remap = nullptr);
int textWidth(const char *s, int scale = 1);
void text(const char *s, int x, int y, int scale = 1, const uint8_t *remap = nullptr);
void textC(const char *s, int cx, int y, int scale = 1, const uint8_t *remap = nullptr);
int numberWidth(int v, DigitSize size);
void number(int v, int cx, int y, DigitSize size, const uint8_t *remap = nullptr);

// Recolor tables: digit and font fills use palette 6/7/8.
extern uint8_t REMAP_RED[64], REMAP_GREEN[64], REMAP_GOLD[64], REMAP_VIOLET[64], REMAP_ORANGE[64],
    REMAP_GRAY[64];
const uint8_t *seatRemap(int seat);
const uint8_t *seatRamp(int seat);  // 5 steps dark..light
void seatSteps(int seat, uint8_t out[6]);

// Juice: shake the whole screen (amp in device px), decays over ms.
void shake(float amp, uint32_t ms);
void kick(float dx, float dy, uint32_t ms);
void freezeView(bool freeze);  // retain the same shake/kick offset while re-presenting
void setScanlines(bool on);
bool scanlines();
void present();

}  // namespace gfx
