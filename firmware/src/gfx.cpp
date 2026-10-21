#include "gfx.h"

#include <M5Dial.h>

#include "assets_gen.h"

namespace gfx {

uint8_t fb[N * N];
uint8_t REMAP_RED[64], REMAP_GREEN[64], REMAP_GOLD[64], REMAP_VIOLET[64], REMAP_ORANGE[64], REMAP_GRAY[64];
static uint8_t seatRemaps[8][64];

static const int NCOLORS = sizeof PALETTE_BE / sizeof PALETTE_BE[0];
static uint16_t palDim[NCOLORS];  // scanline rows, ~80% brightness
static bool scan = true;
static uint32_t clockMs = 0;
uint32_t now() { return clockMs; }
void setTime(uint32_t ms) { clockMs = ms; }
static float kickX = 0, kickY = 0;
static uint32_t kickAt = 0, kickMs = 0;
static bool frozenView = false;
static int lastX = 0, lastY = 0;
static uint8_t outerRing[(N * N + 7) / 8];
static float shakeAmp = 0;
static uint32_t shakeAt = 0, shakeMs = 0;
static uint16_t lineBuf[2][240 * 16];

static void makeRemap(uint8_t *m, const uint8_t *ramp) {
  for (int i = 0; i < 64; ++i) m[i] = i;
  m[LIGHT] = ramp[2];
  m[PALE] = ramp[3];
  m[CREAM] = ramp[4];
}

void init() {
  setTime(millis());
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      int dx = 2 * x + 1 - N, dy = 2 * y + 1 - N, i = y * N + x;
      if (dx * dx + dy * dy > 80 * 80) outerRing[i >> 3] |= 1 << (i & 7);
    }
  makeRemap(REMAP_RED, RAMP_R);
  makeRemap(REMAP_GREEN, RAMP_G);
  makeRemap(REMAP_GOLD, RAMP_W);
  makeRemap(REMAP_VIOLET, RAMP_B);
  makeRemap(REMAP_ORANGE, SEAT_RAMP[5]);
  static const uint8_t grayRamp[5] = {DARK, MID, GRAY, LIGHT, PALE};
  makeRemap(REMAP_GRAY, grayRamp);
  for (int s = 0; s < 8; ++s) makeRemap(seatRemaps[s], SEAT_RAMP[s]);
  for (int i = 0; i < NCOLORS; ++i) {
    uint16_t v = (PALETTE_BE[i] >> 8) | (PALETTE_BE[i] << 8);
    int r = (v >> 11) * 13 / 16, g = ((v >> 5) & 63) * 13 / 16, b = (v & 31) * 13 / 16;
    v = (r << 11) | (g << 5) | b;
    palDim[i] = (v >> 8) | (v << 8);
  }
}

const uint8_t *seatRemap(int seat) { return seatRemaps[seat & 7]; }
const uint8_t *seatRamp(int seat) { return SEAT_RAMP[seat & 7]; }
void seatSteps(int seat, uint8_t out[6]) {
  const uint8_t *r = SEAT_RAMP[seat & 7];
  out[0] = OUTLINE;
  out[1] = DARK;
  for (int i = 0; i < 4; ++i) out[2 + i] = r[i];
}

void px(int x, int y, uint8_t c) {
  if ((unsigned)x < (unsigned)N && (unsigned)y < (unsigned)N) fb[y * N + x] = c;
}

void blit(const uint8_t *src, int w, int h, int x0, int y0, int scale, const uint8_t *remap) {
  for (int sy = 0; sy < h; ++sy) {
    for (int sx = 0; sx < w; ++sx) {
      uint8_t c = src[sy * w + sx];
      if (!c) continue;
      if (remap) c = remap[c];
      for (int by = 0; by < scale; ++by)
        for (int bx = 0; bx < scale; ++bx) px(x0 + sx * scale + bx, y0 + sy * scale + by, c);
    }
  }
}

void fillCircle(int cx, int cy, int r, uint8_t c) {
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x)
      if (x * x + y * y <= r * r + r) px(cx + x, cy + y, c);
}

void circle(int cx, int cy, int r, uint8_t c) {
  for (int y = -r - 1; y <= r + 1; ++y)
    for (int x = -r - 1; x <= r + 1; ++x) {
      int d = x * x + y * y;
      if (d <= r * r + r && d > (r - 1) * (r - 1) + (r - 1)) px(cx + x, cy + y, c);
    }
}

void levels(const uint8_t *lv, const uint8_t *steps, int accent, bool heartbeat) {
  for (int i = 0; i < N * N; ++i) {
    uint8_t l = (i & 1) ? (lv[i >> 1] >> 4) : (lv[i >> 1] & 15);
    uint8_t c = (l == 15) ? 0 : steps[l];
    static const uint8_t redSteps[6] = {OUTLINE, DARK, 10, 11, 12, 13};
    if (heartbeat && l != 15 && !RIM[i] && (outerRing[i >> 3] & (1 << (i & 7)))) c = redSteps[l];
    if (accent >= 0) {
      if (RIM[i] == 1) c = SHADOW;
      else if (RIM[i] == 2) c = accent;
    }
    fb[i] = c;
  }
}

void icon(int id, int x, int y, int scale, const uint8_t *remap) {
  blit(ICONS[id], ICONS_W, ICONS_H, x, y, scale, remap);
}

int textWidth(const char *s, int scale) {
  int n = strlen(s);
  return n ? ((n - 1) * 6 + 7) * scale : 0;
}

void text(const char *s, int x, int y, int scale, const uint8_t *remap) {
  for (int i = 0; s[i]; ++i) {
    const char *p = strchr(FONT_CHARS, toupper(s[i]));
    if (!p) continue;
    blit(FONT[p - FONT_CHARS], FONT_W, FONT_H, x + i * 6 * scale, y, scale, remap);
  }
}

void textC(const char *s, int cx, int y, int scale, const uint8_t *remap) {
  text(s, cx - textWidth(s, scale) / 2, y, scale, remap);
}

int numberWidth(int v, DigitSize size) {
  char buf[8];
  int n = snprintf(buf, sizeof buf, "%d", v);
  return size == BIG ? n * 33 + 1 : n * 25 + 1;
}

void number(int v, int cx, int y, DigitSize size, const uint8_t *remap) {
  char buf[8];
  int n = snprintf(buf, sizeof buf, "%d", v);
  int adv = size == BIG ? 33 : 25;
  int x = cx - numberWidth(v, size) / 2;
  for (int i = 0; i < n; ++i) {
    int g = buf[i] == '-' ? 10 : buf[i] - '0';
    if (size == BIG) blit(DIGITS[g], DIGITS_W, DIGITS_H, x + i * adv, y, 1, remap);
    else blit(DIGITS_MD[g], DIGITS_MD_W, DIGITS_MD_H, x + i * adv, y, 1, remap);
  }
}

void shake(float amp, uint32_t ms) {
  // Never weaken a shake that is still running.
  uint32_t now = gfx::now();
  float cur = (now - shakeAt < shakeMs) ? shakeAmp * (1.0f - (now - shakeAt) / (float)shakeMs) : 0;
  if (amp < cur) return;
  shakeAmp = amp;
  shakeMs = ms;
  shakeAt = now;
}

void kick(float dx, float dy, uint32_t ms) {
  kickX = dx;
  kickY = dy;
  kickMs = ms;
  kickAt = now();
}
void freezeView(bool freeze) { frozenView = freeze; }

void setScanlines(bool on) { scan = on; }
bool scanlines() { return scan; }

void present() {
  auto &d = M5Dial.Display;
  int sx = 0, sy = 0;
  uint32_t t = now() - shakeAt;
  if (t < shakeMs) {
    float a = shakeAmp * (1.0f - t / (float)shakeMs);
    sx = (int)lroundf(a * sinf(t * 0.113f));
    sy = (int)lroundf(a * cosf(t * 0.087f));
  }
  uint32_t kt = now() - kickAt;
  if (kt < kickMs) {
    float decay = 1.0f - kt / (float)kickMs;
    sx += (int)lroundf(kickX * decay);
    sy += (int)lroundf(kickY * decay);
  }
  if (frozenView) { sx = lastX; sy = lastY; }
  else { lastX = sx; lastY = sy; }
  d.startWrite();
  for (int band = 0; band < 240 / 16; ++band) {
    uint16_t *b = lineBuf[band & 1];
    for (int r = 0; r < 16; ++r) {
      int Y = band * 16 + r;
      uint16_t *l = b + r * 240;
      int srcY = Y - sy;
      if ((unsigned)srcY >= 240u) {
        memset(l, 0, 240 * 2);
        continue;
      }
      const uint8_t *row = fb + (srcY >> 1) * N;
      const uint16_t *pal = (scan && (Y & 1)) ? palDim : PALETTE_BE;
      if (sx == 0) {
        for (int x = 0; x < N; ++x) l[2 * x] = l[2 * x + 1] = pal[row[x]];
      } else {
        for (int X = 0; X < 240; ++X) {
          int s = X - sx;
          l[X] = (unsigned)s < 240u ? pal[row[s >> 1]] : 0;
        }
      }
    }
    d.pushImageDMA(0, band * 16, 240, 16, (const lgfx::swap565_t *)b);
  }
  d.waitDMA();
  d.endWrite();
}

}  // namespace gfx
