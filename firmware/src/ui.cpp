#include "ui.h"

#include <Arduino.h>
#include <math.h>
#include "assets_gen.h"
#include "gfx.h"

namespace ui {
using namespace gfx;
static const int RING = 43, MENU_RING = 42;
static Point seats[9][8], menus[11][10], hand[2][7];
static uint32_t touchAt = 0;
static Point finger = {-99, -99};

static Point polar(float angle, int radius) {
  return {60 + (int)lroundf(cosf(angle) * radius), 60 + (int)lroundf(sinf(angle) * radius)};
}

void init() {
  for (int n = 2; n <= 8; ++n)
    for (int i = 0; i < n; ++i) seats[n][i] = polar(-M_PI / 2 + (i + 0.5f) * 2 * M_PI / n, RING);
  for (int n = 2; n <= 10; ++n)
    for (int i = 0; i < n; ++i) {
      float a = -M_PI / 2 + i * 2 * M_PI / n;
      menus[n][i] = polar(a, MENU_RING);
    }
  for (int f = 0; f < 2; ++f)
    for (int i = 0; i < 7; ++i) hand[f][i] = polar((90 + (i - 3) * 30) * M_PI / 180, MENU_RING - f * 2);
}
Point seatPos(int i, int n) { return seats[n][i]; }
Point menuPos(int i, int n) { return menus[n][i]; }
Point handPos(int i, bool focused) { return hand[focused][i]; }

static bool near(Point p, int x, int y, int r) {
  int dx = p.x - x, dy = p.y - y;
  return dx * dx + dy * dy <= r * r;
}
static int hit(const Point *points, int n, int x, int y, int radius) {
  int best = -1, dist = radius * radius + 1;
  for (int i = 0; i < n; ++i) {
    int dx = points[i].x - x, dy = points[i].y - y, d = dx * dx + dy * dy;
    if (d < dist) { best = i; dist = d; }
  }
  return best;
}
int seatHit(int x, int y, int n) { return hit(seats[n], n, x, y, (n >= 7 ? 8 : 9) + 2); }
int menuHit(int x, int y, int n) { return hit(menus[n], n, x, y, (n >= 10 ? 8 : 9) + 2); }
int handHit(int x, int y, int focus) {
  Point points[7];
  for (int i = 0; i < 7; ++i) points[i] = handPos(i, focus == i);
  return hit(points, 7, x, y, 10);
}
void touch(int x, int y, uint32_t now) { finger = {x, y}; touchAt = now; }
void ripple(uint32_t now) {
  if (touchAt && now - touchAt < 250) circle(finger.x, finger.y, 2 + (now - touchAt) / 22, CREAM);
}
static void shadowDisc(Point p, int r) {
  // Odd seat counts put one chip exactly at six o'clock. Keep its shadow's
  // outer pixel inside the mockup's 55.5px safe area, away from the bezel.
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x) {
      int dx = 2 * (p.x + x) + 1 - 120, dy = 2 * (p.y + y) + 1 - 120;
      if (x * x + y * y <= r * r + r && dx * dx + dy * dy <= 111 * 111)
        px(p.x + x, p.y + y, SHADOW);
    }
}
void chip(Point p, int r, const uint8_t *ramp, bool gold, bool flat) {
  bool pressed = touchAt && millis() - touchAt < 130 && near(p, finger.x, finger.y, r + 2);
  if (!flat && !pressed) shadowDisc({p.x, p.y + 2}, r + 1);
  if (gold) fillCircle(p.x, p.y, r + 2, 27);
  fillCircle(p.x, p.y, r + 1, OUTLINE);
  fillCircle(p.x, p.y, r, flat ? (uint8_t)MID : ramp[1]);
  fillCircle(p.x - 1, p.y - 1, r - 3, flat ? (uint8_t)GRAY : ramp[2]);
}
void chipIcon(Point p, int r, int id, bool gold, const uint8_t *remap,
              uint32_t movedAt, uint32_t idleAt, int phase, bool flat, bool bright) {
  const uint8_t *ramp = id == ICON_BACK ? seatRamp(5) : gold ? RAMP_W : nullptr;
  static const uint8_t neutral[5] = {DARK, MID, GRAY, LIGHT, PALE};
  static const uint8_t lit[5] = {DARK, GRAY, LIGHT, PALE, CREAM};
  chip(p, r, ramp ? ramp : bright ? lit : neutral, gold, flat);
  uint32_t now = millis();
  bool bounce = (gold && movedAt && now - movedAt < 240) ||
                (!flat && (int32_t)(now - idleAt) > 3000 && (now / 300) % 12 == (unsigned)phase);
  // Only the glyph bounces, inside its chip's fixed footprint.
  icon(id, p.x - 8, p.y - 8 + (bounce ? -1 : 0), 1, flat ? REMAP_GRAY : remap);
}
void menuIcon(int id, const uint8_t *remap) {
  // A 24px icon fits between the top chip and the centre label at y=58.
  for (int y = 0; y < 24; ++y)
    for (int x = 0; x < 24; ++x) {
      uint8_t c = ICONS[id][(y * ICONS_H / 24) * ICONS_W + x * ICONS_W / 24];
      if (c) px(48 + x, 32 + y, remap ? remap[c] : c);
    }
}
void multChip(Point p, int step, bool gold, bool bright, uint32_t movedAt) {
  static const uint8_t red[5] = {9, 11, 12, 13, 13}, lit[5] = {9, 12, 13, 13, 13};
  chip(p, 8, bright ? lit : red, gold);
  const char *label = step == 10 ? "X10" : step == 5 ? "X5" : "X1";
  // Trim each glyph to its ink so X10 fits without losing the narrow 1.
  uint8_t pixels[19 * FONT_H] = {};
  int w = 0;
  for (int i = 0; label[i]; ++i) {
    const uint8_t *glyph = FONT[strchr(FONT_CHARS, label[i]) - FONT_CHARS];
    int left = FONT_W, right = 0;
    for (int y = 0; y < FONT_H; ++y)
      for (int x = 0; x < FONT_W; ++x)
        if (glyph[y * FONT_W + x] >= LIGHT) { left = min(left, x); right = max(right, x); }
    for (int y = 0; y < FONT_H; ++y)
      for (int x = left; x <= right; ++x) {
        uint8_t c = glyph[y * FONT_W + x];
        if (c >= LIGHT) pixels[y * 19 + w + x - left] = c;
      }
    w += right - left + 2;
  }
  --w;
  int bounce = gold && movedAt && millis() - movedAt < 240 ? -1 : 0;
  int x0 = p.x - w / 2, y0 = p.y - 4 + bounce;
  for (int y = 0; y < FONT_H; ++y)
    for (int x = 0; x < w; ++x)
      if (pixels[y * 19 + x])
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx) px(x0 + x + dx, y0 + y + dy, OUTLINE);
  for (int y = 0; y < FONT_H; ++y)
    for (int x = 0; x < w; ++x)
      if (pixels[y * 19 + x]) px(x0 + x, y0 + y, pixels[y * 19 + x]);
}
static void rect(int x, int y, int w, int h, uint8_t c) {
  for (int j = 0; j < h; ++j)
    for (int i = 0; i < w; ++i)
      if (!((i == 0 || i == w - 1) && (j == 0 || j == h - 1))) px(x + i, y + j, c);
}
void pill(const char *label, int cy, uint8_t fill, uint8_t shade, int width, bool flat) {
  int w = width ? width : textWidth(label) + 6, x = 60 - w / 2, y = cy - 6;
  bool pressed = touchAt && millis() - touchAt < 130 && pillHit(finger.x, finger.y, cy, label, w);
  if (!flat && !pressed) rect(x, y + 2, w, 13, SHADOW);
  rect(x - 1, y - 1, w + 2, 15, OUTLINE);
  rect(x, y, w, 13, fill);
  rect(x, y + 11, w, 2, shade);
  textC(label, 60, cy - 5);
}
bool pillHit(int x, int y, int cy, const char *label, int width) {
  int w = width ? width : textWidth(label) + 6;
  return abs(x - 60) <= w / 2 + 1 && y >= cy - 7 && y <= cy + 8;
}
void hint(const char *key, const char *word, int y, int x) {
  int kw = textWidth(key) + 4;
  if (x < 0) x = 60 - (kw + 2 + textWidth(word)) / 2;
  rect(x, y, kw, 12, GRAY);
  rect(x + 1, y + 1, kw - 2, 10, SHADOW);
  text(key, x + 2, y + 1);
  text(word, x + kw + 2, y + 1);
}
void tooltip(const char *const *keys, const char *const *words, int rows) {
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x)
      if (fb[y * N + x] && !((x + y) & 1)) px(x, y, SHADOW);
  int h = rows * 13 + 5, y = 60 - h / 2;
  rect(22, y - 1, 76, h + 2, OUTLINE);
  rect(23, y, 74, h, DARK);
  for (int i = 0; i < rows; ++i) hint(keys[i], words[i], y + 3 + i * 13, 26);
}
static int fittedWidth(int v, int maxWidth) { return min(numberWidth(v, MD), maxWidth); }
void chevrons(int v, int y, int maxWidth) {
  int w = fittedWidth(v, maxWidth), x = 60 - w / 2;
  for (int row = 0; row < 5; ++row) {
    int width = 3 - abs(row - 2);
    for (int j = 0; j < width; ++j) {
      px(x - 4 - j, y + 15 + row, OUTLINE);
      px(x + w + 3 + j, y + 15 + row, OUTLINE);
      px(x - 3 - j, y + 14 + row, 27);
      px(x + w + 2 + j, y + 14 + row, 27);
    }
  }
}
void number(int v, int y, const uint8_t *remap, int maxWidth) {
  int full = numberWidth(v, MD), w = fittedWidth(v, maxWidth);
  if (full == w) { gfx::number(v, 60, y, MD, remap); return; }
  // Fit large or negative totals to the same centre budget, using the real digits.
  char buf[8];
  snprintf(buf, sizeof buf, "%d", v);
  int h = DIGITS_MD_H * w / full, y0 = y + (DIGITS_MD_H - h) / 2;
  for (int yy = 0; yy < h; ++yy)
    for (int xx = 0; xx < w; ++xx) {
      int sx = xx * full / w, g = sx / 25;
      if (g >= (int)strlen(buf)) continue;
      int id = buf[g] == '-' ? 10 : buf[g] - '0';
      uint8_t c = DIGITS_MD[id][(yy * DIGITS_MD_H / h) * DIGITS_MD_W + sx % 25];
      if (c) px(60 - w / 2 + xx, y0 + yy, remap ? remap[c] : c);
    }
}
void arrowLine(const char *before, const char *after, int y,
               const uint8_t *beforeRemap, const uint8_t *afterRemap) {
  int w = textWidth(before) + 9 + textWidth(after), x = 60 - w / 2;
  text(before, x, y, 1, beforeRemap);
  x += textWidth(before) + 1;
  for (int j = 0; j < 5; ++j)
    for (int i = 0; i < 5; ++i)
      if ((j == 2 && i < 4) || (i >= 2 && i <= 4 - abs(j - 2))) px(x + i, y + 2 + j, CREAM);
  text(after, x + 8, y, 1, afterRemap);
}
}  // namespace ui
