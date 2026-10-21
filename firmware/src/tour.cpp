#include "tour.h"
#include "assets_gen.h"
#include "audio.h"
#include "game.h"
#include "gfx.h"
#include "ui.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>

namespace tour {
using namespace gfx;
static bool running = false, leave = false, changed = false, done = false;
static int lesson = INTRO, stage = 0, shown = 0, letters = 0, count = 0;
static uint32_t typedAt, idleAt, demoAt, doneAt, nopeAt, leaveAt;
static bool demoOn = false, firstDemo = false, nope = false;
static int lifeBefore = 40, multBefore = 1, cmdBefore = 0;
static View view = {OVERVIEW, 1, 0, 1, 0, false, false};
struct Line { const char *text, *key; };
struct Scene {
  Line lines[4];
  int rows, cx, y;
  bool top, lit;
  int x, sy, r;  // negative: number box, zero: no spot
};
static Scene scene;
static uint8_t darker[64], ink[64], red[64], gray[64], keyInk[64];
static uint8_t spot[N * N];  // 1 lit, 2..25 edge dash sectors
struct Dash { uint16_t i; uint8_t sector; };
static Dash dashes[640];
static int dashN = 0;
static uint16_t radius2[N * N];  // doubled pixel centres, no per-frame sqrt
static ui::Point rim[360][4], pip[2][8];
static bool initialized = false;

static int age(uint32_t at) { return max(0, (int)(int32_t)(gfx::now() - at)); }
bool active() { return running; }
int step() { return running ? lesson : -1; }
int typing() { return running ? max(0, count - shown) : 0; }
int demo() { return demoOn ? (!strcmp(scene.lines[scene.rows - 1].key, "TURN") ? 1 :
    !strcmp(scene.lines[scene.rows - 1].key, "PRESS") ? 2 :
    !strcmp(scene.lines[scene.rows - 1].key, "HOLD") ? 3 : 4) : 0; }
int phase() { return lesson == LIFE ? changed : stage; }
bool celebrating() { return running && done && !leave; }
bool leaving() { return running && leave; }

static void init() {
  if (initialized) return;
  initialized = true;
  for (int i = 0; i < 64; ++i) {
    darker[i] = keyInk[i] = i;
    ink[i] = i ? DARK : 0;
    red[i] = i ? 10 : 0;
    gray[i] = i ? MID : 0;
  }
  ink[PALE] = MID; red[PALE] = 9; gray[PALE] = GRAY; keyInk[PALE] = LIGHT;
  static const uint8_t ramps[][5] = {{9,10,11,12,13}, {14,15,16,17,18}, {19,20,21,22,23},
      {24,25,26,27,28}, {1,29,30,31,7}, {2,3,4,5,6}, {32,33,34,35,36},
      {37,38,39,40,41}, {42,43,44,45,46}};
  for (auto &r : ramps)
    for (int i = 0; i < 5; ++i) darker[r[i]] = r[max(0, i - 2)];
  for (int i = 1; i <= 8; ++i) darker[i] = max(1, i - 3);
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      int dx = 2 * x + 1 - 120, dy = 2 * y + 1 - 120;
      radius2[y * N + x] = dx * dx + dy * dy;
    }
  for (int a = 0; a < 360; ++a)
    for (int j = 0; j < 4; ++j)
      rim[a][j] = {60 + (int)lroundf(cosf(a * M_PI / 180) * (56 + j)),
                   60 + (int)lroundf(sinf(a * M_PI / 180) * (56 + j))};
  for (int top = 0; top < 2; ++top)
    for (int i = 0; i < 8; ++i) {
      float a = ((top ? -90 : 90) + (i + 1 - 4.5f) * 7 * (top ? 1 : -1)) * M_PI / 180;
      pip[top][i] = {(int)floorf(60 + cosf(a) * 51), (int)floorf(60 + sinf(a) * 51)};
    }
}

static int totalCmd() {
  int n = 0;
  for (int p = 0; p < 4; ++p) for (int s = 0; s < 4; ++s) n += game::t.cmd[p][s];
  return n;
}
static void mask() {
  memset(spot, 0, sizeof spot);
  dashN = 0;
  if (!scene.r) return;
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      int i = y * N + x;
      if (scene.r < 0) {
        int y0 = scene.r == -2 ? 30 : 20, y1 = scene.r == -2 ? 72 : 61;
        if (x >= 31 && x <= 88 && y >= y0 && y <= y1) spot[i] = 1;
        else if (x >= 30 && x <= 89 && y >= y0 - 1 && y <= y1 + 1) spot[i] = 2 + ((x + y) / 2 % 2);
      } else {
        int dx = x - scene.x, dy = y - scene.sy, d = dx * dx + dy * dy;
        if (d <= scene.r * scene.r) spot[i] = 1;
        else if (d * 100 <= (scene.r * 10 + 12) * (scene.r * 10 + 12))
          spot[i] = 2 + (int)((atan2f(dy, dx) + M_PI) * 24 / (2 * M_PI)) % 24;
      }
      if (spot[i] >= 2 && dashN < (int)(sizeof dashes / sizeof dashes[0])) dashes[dashN++] = {(uint16_t)i, (uint8_t)(spot[i] - 2)};
    }
}
static void script() {
  scene = {};
  scene.cx = 60; scene.y = 31; scene.rows = 3; scene.top = true;
  if (leave) {
    scene.lines[0] = {"LEAVE THE", nullptr}; scene.lines[1] = {"TOUR?", nullptr};
    scene.lines[2] = {"STAY", "PRESS"}; scene.lines[3] = {"LEAVE", "HOLD"};
    scene.rows = 4; scene.top = false; scene.y = 34;
  } else switch (lesson) {
    case INTRO:
      scene.lines[0] = {"GO", "PRESS"}; scene.rows = 1; break;
    case PICK: case OPEN: {
      scene.lines[0] = {lesson == PICK ? "EACH CHIP IS" : "NICE!", nullptr};
      scene.lines[1] = {lesson == PICK ? "A PLAYER." : "NOW OPEN IT.", nullptr};
      scene.lines[2] = {lesson == PICK ? "PICK" : "OPEN", lesson == PICK ? "TURN" : "PRESS"};
      ui::Point p = ui::seatPos(view.seat, 4);
      scene.x = p.x; scene.sy = p.y; scene.r = 13;
      scene.top = p.y > 60; scene.y = scene.top ? 31 : 48;
      break;
    }
    case LIFE:
      scene.lines[0] = {"THEIR LIFE.", nullptr};
      scene.lines[1] = {changed ? "DONE" : "TRY IT", changed ? "PRESS" : "TURN"};
      scene.rows = 2; scene.y = 65; scene.top = false; scene.r = -1; break;
    case UNDO:
      scene.lines[0] = {"OOPS? EASY.", nullptr}; scene.lines[1] = {"JUST REWIND.", nullptr};
      scene.lines[2] = {"UNDO", "TAP"}; scene.y = 48; scene.top = false;
      scene.x = 60; scene.sy = 31; scene.r = 12; break;
    case MULT:
      scene.lines[0] = {"BIG SWING?", nullptr}; scene.lines[1] = {"X5 OR X10.", nullptr};
      scene.lines[2] = {"MULT", "TAP"}; scene.cx = 66;
      { ui::Point p = ui::handPos(4); scene.x = p.x; scene.sy = p.y; scene.r = 12; } break;
    case SWORD:
      if (stage == 0) {
        scene.lines[0] = {"CMDR DAMAGE", nullptr}; scene.lines[1] = {"LIVES HERE.", nullptr};
        scene.lines[2] = {"SWORD", "TAP"}; scene.cx = 52; scene.y = 30;
        ui::Point p = ui::handPos(1); scene.x = p.x; scene.sy = p.y; scene.r = 12;
      } else if (stage <= 2) {
        scene.lines[0] = {stage == 1 ? "HOW MUCH" : "NEXT", stage == 1 ? "TURN" : "PRESS"};
        scene.rows = 1; scene.top = false; scene.y = 78;
        scene.r = -2;
      } else {
        scene.lines[0] = {"WHO HIT?", nullptr};
        scene.lines[1] = {stage == 3 ? "PICK" : "DEAL", stage == 3 ? "TURN" : "PRESS"};
        scene.rows = 2;
        ui::Point p = stage == 4 ? ui::Point{60, 77} : ui::seatPos(view.cmdSource, 4);
        scene.top = p.y > 60; scene.y = scene.top ? 31 : 48;
        scene.x = p.x; scene.sy = p.y; scene.r = stage == 4 ? 12 : 13;
      }
      break;
    case HEART:
      if (stage == 0) {
        scene.lines[0] = {"HIT EVERY", nullptr}; scene.lines[1] = {"OPPONENT.", nullptr};
        scene.lines[2] = {"HEART", "TAP"}; scene.cx = 52;
        ui::Point p = ui::handPos(0, true); scene.x = p.x; scene.sy = p.y; scene.r = 12;
      } else {
        scene.lines[0] = {"EACH OPPONENT", nullptr};
        scene.lines[1] = {stage == 1 ? "CHARGE" : "RELEASE", stage == 1 ? "TURN" : "PRESS"};
        scene.rows = 2; scene.y = 65; scene.top = false; scene.r = -1;
      }
      break;
    case MENU:
      scene.lines[0] = {"DICE AND MORE", nullptr}; scene.lines[1] = {"MENU", "HOLD"};
      scene.rows = 2; scene.y = 57; scene.top = false; break;
    case READY:
      scene.lines[0] = {"YOU ARE", nullptr}; scene.lines[1] = {"READY!", nullptr};
      scene.lines[2] = {"PLAY", "PRESS"}; scene.y = 48; scene.top = false; scene.lit = true; break;
  }
  if (done && !leave) { scene.lines[0] = {"NICE!", nullptr}; scene.rows = 1; scene.r = 0; }
  count = 0;
  for (int i = 0; i < scene.rows; ++i) {
    count += strlen(scene.lines[i].text);
    if (scene.lines[i].key) count += strlen(scene.lines[i].key);
  }
  mask();
}
static void words() {
  script();
  shown = letters = 0; typedAt = idleAt = gfx::now();
  demoOn = firstDemo = false;
  audio::stopChatter();
}
void start() {
  if (running) return;
  init();
  game::beginPractice();
  running = true; leave = done = changed = nope = false;
  lesson = INTRO; stage = 0;
  view = {OVERVIEW, 1, 0, 1, 0, false, false};
  words();
  shown = count;  // The intro card's printed prompts are immediate.
}
static void finish(bool completed) {
  audio::stopChatter();
  game::endPractice();
  game::settings.tipsSeen |= TIP_TOUR | (completed ? 7 : 0);
  game::saveSettings();
  running = demoOn = false;
}
static void got() {
  done = true; doneAt = gfx::now();
  script(); shown = count;
  demoOn = false;
  audio::stopChatter();
  audio::sfx(audio::SFX_COIN_LAND);
}
static void substep(int n) { stage = n; words(); }
static void reject() { nope = true; nopeAt = gfx::now(); audio::sfx(audio::SFX_NOPE); }
void filter(Input &in, const View &v) {
  if (!running || !(in.turn || in.press || in.hold || in.tap)) return;
  view = v; idleAt = gfx::now(); demoOn = false; firstDemo = true;
  audio::stopChatter();
  bool swallow = true;
  if (shown < count) shown = count;
  else if (in.tap && in.tx >= 46 && in.tx < 74 &&
           in.ty >= (lesson == INTRO && !leave ? 33 : scene.top ? 2 : 88) &&
           in.ty < (lesson == INTRO && !leave ? 61 : scene.top ? 30 : 116)) {
    leave = true; leaveAt = gfx::now(); words();
  } else if (leave) {
    if (in.hold) finish(false);
    else if (in.press) { leave = false; if (done) doneAt += age(leaveAt); words(); if (done) shown = count; }
    else reject();
  } else if (lesson == INTRO) {
    if (in.hold) finish(false);
    else if (in.press) { lesson = PICK; words(); }
    else reject();
  } else if (lesson == READY) {
    if (in.press) finish(true); else reject();
  } else if (!done && !v.busy) {
    const char *key = scene.lines[scene.rows - 1].key;
    bool valid = key && ((!strcmp(key, "TURN") && in.turn && !in.press && !in.hold && !in.tap) ||
        (!strcmp(key, "PRESS") && in.press && !in.turn && !in.hold && !in.tap) ||
        (!strcmp(key, "HOLD") && in.hold && !in.turn && !in.press && !in.tap) ||
        (!strcmp(key, "TAP") && in.tap && !in.turn && !in.press && !in.hold &&
         (in.tx - scene.x) * (in.tx - scene.x) + (in.ty - scene.sy) * (in.ty - scene.sy) <= 100));
    if (valid) {
      if (in.turn) in.turn = in.turn > 0 ? 1 : -1;
      if (lesson == SWORD && stage == 1 && (v.cmdAmount + in.turn * game::settings.multStep < 1 ||
          v.cmdAmount + in.turn * game::settings.multStep > 10)) valid = false;
      if (lesson == HEART && stage == 1 && in.turn < 0) valid = false;
    }
    if (valid) swallow = false; else reject();
  }
  if (swallow) { in.turn = 0; in.press = in.hold = in.tap = false; }
}

static void type() {
  if (shown >= count) return;
  int n = min(count, shown + age(typedAt) / 30);
  if (n == shown) return;
  int offset = 0;
  for (int row = 0; row < scene.rows; ++row) {
    const Line &ln = scene.lines[row];
    int kw = ln.key ? strlen(ln.key) : 0, len = strlen(ln.text);
    int lastLetter = -1;
    for (int j = 0; j < len; ++j) if (ln.text[j] >= 'A' && ln.text[j] <= 'Z') lastLetter = j;
    for (int j = 0; j < kw + len; ++j) {
      char c = j < kw ? ln.key[j] : ln.text[j - kw];
      int at = offset + j;
      if (at < shown || at >= n || c < 'A' || c > 'Z') continue;
      ++letters;
      bool end = j >= kw + lastLetter - 1 && (ln.text[len - 1] == '?' || ln.text[len - 1] == '!');
      if (!(letters & 1)) audio::chatter(c, end ? ln.text[len - 1] : 0);
    }
    offset += kw + len;
  }
  typedAt += (n - shown) * 30;
  shown = n;
  if (shown == count && !leave) { demoAt = gfx::now(); demoOn = true; firstDemo = true; }
}
Screen update(const View &v) {
  if (!running) return v.screen;
  view = v;
  if (leave) { type(); return v.screen; }
  if (done) {
    if (age(doneAt) < 1320) return v.screen;
    done = false; changed = false; stage = 0; ++lesson;
    lifeBefore = game::t.life[v.seat]; multBefore = game::settings.multStep; cmdBefore = totalCmd();
    words();
    if (lesson == MULT || lesson == HEART) return PLAYER;
    if (lesson == READY) {
      game::newTable(4, 40); game::t.started = true;
      return OVERVIEW;
    }
    return v.screen;
  }
  if (lesson == PICK && v.seat != 1) got();
  else if (lesson == OPEN && v.screen == PLAYER) { lifeBefore = game::t.life[v.seat]; got(); }
  else if (lesson == LIFE) {
    if (!changed && game::t.life[v.seat] != lifeBefore) { changed = true; words(); }
    else if (changed && v.screen == OVERVIEW) got();
  } else if (lesson == UNDO && !game::peekUndo()) got();
  else if (lesson == MULT && game::settings.multStep != multBefore) got();
  else if (lesson == SWORD) {
    if (stage == 0 && v.screen == CMDR_AMOUNT) substep(1);
    else if (stage == 1 && v.cmdAmount != 1) substep(2);
    else if (stage == 2 && v.screen == CMDR_SOURCE) substep(3);
    else if (stage == 3 && v.cmdSource != (v.seat + 1) % 4) substep(4);
    else if (totalCmd() > cmdBefore && !v.busy) got();
  } else if (lesson == HEART) {
    if (stage == 0 && v.burn) substep(1);
    else if (stage == 1 && v.burnAmount > 0) substep(2);
    else if (stage == 2 && !v.burn && v.screen == OVERVIEW) got();
  } else if (lesson == MENU && v.screen == TMENU) got();
  type();
  if (nope && age(nopeAt) >= 300) nope = false;
  if (!done && shown == count && lesson != INTRO) {
    int duration = demo() == 1 ? 840 : demo() == 2 ? 1270 : demo() == 3 ? 1990 : 1470;
    if (demoOn && age(demoAt) >= duration) demoOn = false;
    if (!demoOn && (!firstDemo || age(idleAt) >= 3000)) {
      demoOn = firstDemo = true; demoAt = gfx::now(); idleAt = gfx::now();
    }
  }
  return v.screen;
}

// Rounded-corner fill, a memset per row.
static void rect(int x, int y, int w, int h, uint8_t c) {
  for (int j = 0; j < h; ++j) {
    int yy = y + j, corner = j == 0 || j == h - 1;
    int x0 = max(0, x + corner), x1 = min(N, x + w - corner);
    if ((unsigned)yy < (unsigned)N && x1 > x0) memset(fb + yy * N + x0, c, x1 - x0);
  }
}
static int width(const char *s) { return strlen(s) * 6 - 1; }
static void partial(const char *s, int x0, int y0, int n, const uint8_t *rm) {
  int len = min((int)strlen(s), max(0, n));
  for (int i = 0; i < len; ++i) {
    const char *p = strchr(FONT_CHARS, s[i]);
    if (!p) continue;
    for (int y = 0; y < 7; ++y) for (int x = 0; x < 5; ++x) {
      uint8_t c = FONT[p - FONT_CHARS][(y + 1) * FONT_W + x + 1];
      if (c != CREAM && c != PALE) continue;
      px(x0 + i * 6 + x, y0 + y, rm ? rm[c] : c);
    }
  }
}
static int keyWidth(const char *key) { return textWidth(key) + 4; }
static void keyLine(const Line &ln, int cx, int y, int n, bool blink = false) {
  int kw = keyWidth(ln.key), kl = strlen(ln.key);
  int x = cx - (kw + 3 + width(ln.text)) / 2;
  rect(x, y, kw, 12, GRAY);
  rect(x + 1, y + 1, kw - 2, 10, SHADOW);
  if (!blink) {
    char key[6]; int len = min(5, min(kl, max(0, n)));
    memcpy(key, ln.key, len); key[len] = 0;
    text(key, x + 2, y + 1, 1, keyInk);
  }
  partial(ln.text, x + kw + 3, y + 3, n - kl, red);
}
static void bubble() {
  int w = 0, h = 3;
  for (int i = 0; i < scene.rows; ++i) {
    const Line &ln = scene.lines[i];
    w = max(w, width(ln.text) + (ln.key ? keyWidth(ln.key) + 3 : 0));
    h += ln.key ? 14 : 9;
  }
  w += 8;
  int x = scene.cx - w / 2, y = scene.y;
  rect(x, y + 2, w, h, SHADOW);
  rect(x - 1, y - 1, w + 2, h + 2, OUTLINE);
  rect(x, y, w, h, CREAM);
  rect(x, y + h - 2, w, 2, PALE);
  for (int k = 0; k < 3; ++k)
    for (int xx = scene.cx - 2 + k; xx <= scene.cx + 2 - k; ++xx)
      px(xx, scene.top ? y - 1 - k : y + h + k,
         xx == scene.cx - 2 + k || xx == scene.cx + 2 - k ? OUTLINE : scene.top ? CREAM : PALE);
  y += 3;
  int n = shown;
  for (int i = 0; i < scene.rows; ++i) {
    const Line &ln = scene.lines[i];
    if (ln.key) {
      keyLine(ln, scene.cx, y, n, age(idleAt) >= 2500 && (gfx::now() / 180) % 2);
      n -= strlen(ln.key); y += 14;
    } else { partial(ln.text, scene.cx - width(ln.text) / 2, y, n, ink); y += 9; }
    n -= strlen(ln.text);
  }
}
static void sol(int pose, int y0) {
  for (int y = 0; y < 28; ++y) for (int x = 0; x < 28; ++x) {
    int xx = 46 + x, yy = y0 + y;
    if (yy < 0 || yy >= N || radius2[yy * N + xx] > 112 * 112) continue;
    uint8_t c = SOL[pose][y * 28 + x];
    if (c) px(xx, yy, c);
  }
}
static void rimDot(int deg, uint8_t c, int width) {
  int a = (deg % 360 + 360) % 360;
  for (int j = 0; j <= min(width, 3); ++j) px(rim[a][j].x, rim[a][j].y, c);
}
static void ringAt(int cx, int cy, int r, uint8_t c, bool checker = false, bool pixelCenter = false) {
  for (int y = max(0, cy - r - 2); y <= min(119, cy + r + 2); ++y)
    for (int x = max(0, cx - r - 2); x <= min(119, cx + r + 2); ++x) {
      int dx = 2 * x + 1 - cx * 2 - pixelCenter, dy = 2 * y + 1 - cy * 2 - pixelCenter;
      int d = dx * dx + dy * dy;
      int outer = r * 10 + (checker ? 10 : 11);
      if (d > 4 * r * r && d * 25 <= outer * outer && (!checker || !((x + y) & 1))) px(x, y, c);
    }
}
static void sink(int dy, uint8_t rimColor) {
  memmove(fb + dy * N, fb, (N - dy) * N);
  memset(fb, 0, dy * N);
  for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
    int i = y * N + x, d = radius2[i];
    if (d > 120 * 120) { fb[i] = 0; continue; }
    int v = 2 * y + 1 - 120;
    int shifted = d - v * v + (v - 2 * dy) * (v - 2 * dy);
    if (shifted > 112 * 112) fb[i] = SHADOW;
    if (d > 111 * 111 && d <= 116 * 116) fb[i] = rimColor;
    if (d > 116 * 116) fb[i] = SHADOW;
  }
}
static void comets(int head) {
  for (int k = 0; k < 3; ++k) {
    int h = head + k * 120;
    for (int j = 30; j >= 0; --j) {
      uint8_t c = j < 3 ? CREAM : j < 9 ? 28 : j < 18 ? 27 : 26;
      rimDot(h - j * 40 / 30, c, j < 18 ? 3 : 2);
    }
    for (int j = 1; j <= 3; ++j) {
      rimDot(h + (int)lroundf(j * 1.5f), CREAM, 3 - j);
      float a = (h - j * 1.2f) * M_PI / 180;
      for (int r : {56 - j, 59 + j})
        if (r < 60) px(60 + lroundf(cosf(a) * r), 60 + lroundf(sinf(a) * r), 28);
    }
  }
}
static void finger(int ms) {
  // Fingertip coordinates, relative to the taught touch target.
  static const int path[][2] = {{44,39}, {28,25}, {14,13}, {6,6}, {2,2}, {1,1}};
  int dx = 70, dy = 99, pose = FINGER_POINT, r = 0;
  if (ms < 400) return;
  if (ms < 700) { int i = (ms - 400) / 50; dx = path[i][0]; dy = path[i][1]; }
  else if (ms < 860) { dx = 0; dy = 1; pose = FINGER_PRESS; r = ms < 790 ? 9 : 12; }
  else if (ms < 930) { dx = 1; dy = 2; r = 15; }
  else if (ms < 1230) { dx = 3; dy = 5; }
  else if (ms < 1470) { int i = 5 - (ms - 1230) / 40; dx = path[i][0] + 3; dy = path[i][1] + 5; }
  else return;
  if (r) ringAt(scene.x, scene.sy, r, r == 15 ? 27 : CREAM, false, true);
  blit(FINGER[pose], 16, 20, scene.x + dx - 4, scene.sy + dy - 1);
}
void draw() {
  if (!running) return;
  int ms = age(demoAt), kind = demo();
  if (lesson == INTRO && !leave) {
    static const uint8_t neutral[] = {SHADOW, OUTLINE, DARK, MID, GRAY, LIGHT};
    levels(SWIRL_LV[gfx::now() / 100 % 24], neutral, MID);
    blit(SOL_CARD[0], 66, 88, 27, 16);
    int pose = nope && age(nopeAt) < 300 ? SOL_NOPE : gfx::now() % 3200 > 3050 ? SOL_BLINK : SOL_POINT;
    blit(SOL[pose], 28, 28, 46, 33);
    keyLine({"GO", "PRESS"}, 60, 76, 7);
    partial("HOLD SKIP", 60 - width("HOLD SKIP") / 2, 91, 9, gray);
    return;
  }
  if (!scene.lit) {
    // Checker dim: odd (x + y) steps down two shades, even goes to shadow. One pass per parity
    // keeps the inner loop to a load, a test and a store; the full-screen pass is the tour's cost.
    for (int y = 0; y < N; ++y) {
      uint8_t *row = fb + y * N;
      const uint8_t *lit = spot + y * N;
      for (int x = (y + 1) & 1; x < N; x += 2)
        if (row[x] && lit[x] != 1) row[x] = darker[row[x]];
      for (int x = y & 1; x < N; x += 2)
        if (row[x] && lit[x] != 1) row[x] = SHADOW;
    }
    int phase = gfx::now() / 90;
    for (int k = 0; k < dashN; ++k)
      if (!((dashes[k].sector + phase) & 1)) fb[dashes[k].i] = 27;
  }
  if (kind == 1) comets((ms / 70) * 10);
  if (kind == 2 && ms >= 550 && ms < 780) ringAt(60, 60, ms < 620 ? 46 : ms < 700 ? 36 : 26, CREAM, true);
  int pose = shown < count ? ((gfx::now() / 90) % 2 ? SOL_TALK : SOL_TALK2) :
      gfx::now() % 3200 > 3050 ? SOL_BLINK : gfx::now() / 400 % 2 ? SOL_BOB : SOL_IDLE;
  if (lesson == OPEN || lesson == MULT) pose = shown < count ? pose : SOL_POINT;
  if (lesson == READY) pose = SOL_CHEER;
  if (leave || (nope && age(nopeAt) < 300)) pose = SOL_NOPE;
  if (done && !leave) pose = age(doneAt) >= 720 ? SOL_IDLE : age(doneAt) < 160 || age(doneAt) >= 580 ? SOL_CHEER : SOL_TAP;
  int solY = scene.top ? 2 : 88;
  if (!done && age(idleAt) >= 2500) solY += gfx::now() / 150 % 2 ? 1 : -1;
  sol(pose, solY);
  if (lesson >= PICK && lesson <= MENU && !leave) {
    int completed = lesson - 1 + (done && age(doneAt) >= 580 ? 1 : 0);
    for (int i = 0; i < 8; ++i) {
      ui::Point p = pip[!scene.top][i];
      uint8_t c = i < completed ? 26 : i == lesson - 1 ? 11 : GRAY;
      for (int k = 0; k < 4; ++k) px(p.x + k % 2, p.y + k / 2, c);
    }
  }
  bubble();
  if (done && !leave && age(doneAt) >= 160 && age(doneAt) < 580) {
    ui::Point p = pip[!scene.top][lesson - 1];
    float t = constrain((age(doneAt) - 280) / 300.0f, 0.0f, 1.0f), u = 1 - t;
    float sy = scene.top ? 22 : 98, cy = scene.top ? 70 : 50;
    for (int i = 0; i < 2; ++i) {
      int sx = i ? 70 : 50, cx = sx + (i ? 30 : -30);
      int x = floorf(u * u * sx + 2 * u * t * cx + t * t * p.x);
      int y = floorf(u * u * sy + 2 * u * t * cy + t * t * p.y);
      blit(MANA[MANA_C], 11, 11, x - 5, y - 5);
    }
  }
  if (kind == 4) finger(ms);
  // Knob demos move the finished face, never its scale or letter spacing.
  if (kind == 2 && ms >= 500 && ms < 780) sink(ms < 550 ? 1 : 2, ms < 550 ? 25 : ms < 620 ? 27 : 26);
  if (kind == 3 && ms >= 500 && ms < 1390) {
    sink(ms < 550 ? 1 : 2, ms >= 1270 ? 27 : 25);
    if (ms >= 550) {
      int end = min(360, ((ms - 550) / 90 + 1) * 45);
      for (int a = 0; a <= end; ++a) rimDot(a - 90, a > end - 10 ? CREAM : 28, 2);
    }
  }
}
}  // namespace tour
