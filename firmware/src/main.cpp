// Balatro-style MTG life counter for the M5Stack Dial.
//
// Everything renders into a 120x120 indexed framebuffer (the art's native
// resolution), which present() expands through the palette to 240x240 RGB565
// and streams to the GC9A01 with DMA, 16 device rows at a time.
//
// Controls: knob = change value, press = menu / select, hold = back to life,
// tap = open menu / select in menu / reroll / next opponent.
// Serial test harness (115200): "+n" "-n" turn, "b" press, "B" hold,
// "t x y" tap (device px), "d" dump framebuffer, "s" print state.
#include <M5Dial.h>
#include "assets_gen.h"

static const int BUZZER_PIN = 3;
static const int BUTTON_PIN = 42;  // knob press, active low
static const int TOUCH_I2C_PORT = 1;
static const int TOUCH_ADDR = 0x38;
static const uint32_t TOUCH_FREQ = 400000;
static const int ENC_PER_STEP = 4;  // quadrature counts per detent
static const int ENC_DIR = 1;       // flip if clockwise should go the other way

static const uint8_t SHADOW = 1, OUTLINE = 2;
static const uint32_t BATCH_MS = 1500;  // changes closer than this undo together

// ---------------------------------------------------------------------------
// Framebuffer and drawing

static const int N = 120;
static uint8_t fb[N * N];

static inline void px(int x, int y, uint8_t c) {
  if ((unsigned)x < (unsigned)N && (unsigned)y < (unsigned)N) fb[y * N + x] = c;
}

// Blit an 8bpp sprite (0 = transparent), integer scaled, optional recolor.
static void blit(const uint8_t *src, int w, int h, int x0, int y0, int scale = 1,
                 const uint8_t *remap = nullptr) {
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

static void fillCircle(int cx, int cy, int r, uint8_t c) {
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x)
      if (x * x + y * y <= r * r + r) px(cx + x, cy + y, c);
}

// Background from a 4bpp level map: level -> palette via a 6-step list.
static void drawLevels(const uint8_t *lv, const uint8_t *steps, int accent) {
  for (int i = 0; i < N * N; ++i) {
    uint8_t l = (i & 1) ? (lv[i >> 1] >> 4) : (lv[i >> 1] & 15);
    uint8_t c = (l == 15) ? 0 : steps[l];
    if (accent >= 0) {
      if (RIM[i] == 1) c = SHADOW;
      else if (RIM[i] == 2) c = accent;
    }
    fb[i] = c;
  }
}

static void drawIcon(int id, int x, int y, int scale = 1) { blit(ICONS[id], ICONS_W, ICONS_H, x, y, scale); }

static int textWidth(const char *s, int scale = 1) {
  int n = strlen(s);
  return n ? ((n - 1) * 6 + 7) * scale : 0;
}

static void drawText(const char *s, int x, int y, int scale = 1, const uint8_t *remap = nullptr) {
  for (int i = 0; s[i]; ++i) {
    const char *p = strchr(FONT_CHARS, toupper(s[i]));
    if (!p) continue;
    blit(FONT[p - FONT_CHARS], FONT_W, FONT_H, x + i * 6 * scale, y, scale, remap);
  }
}

static void drawTextC(const char *s, int cx, int y, int scale = 1, const uint8_t *remap = nullptr) {
  drawText(s, cx - textWidth(s, scale) / 2, y, scale, remap);
}

// Big life digits: 34x48 cells, 33px advance (outlines overlap by one).
static void drawNumber(int v, int cx, int y, const uint8_t *remap = nullptr) {
  char buf[8];
  snprintf(buf, sizeof buf, "%d", v);
  int n = strlen(buf);
  int x = cx - (n * 33 + 1) / 2;
  for (int i = 0; i < n; ++i) {
    int g = buf[i] == '-' ? 10 : buf[i] - '0';
    blit(DIGITS[g], DIGITS_W, DIGITS_H, x + i * 33, y, 1, remap);
  }
}

// Recolor tables: the digit/font fill uses palette 6, 7, 8 (light..cream).
static uint8_t REMAP_RED[32], REMAP_GREEN[32], REMAP_GOLD[32], REMAP_VIOLET[32];
static void makeRemap(uint8_t *m, const uint8_t *ramp) {
  for (int i = 0; i < 32; ++i) m[i] = i;
  m[6] = ramp[2];
  m[7] = ramp[3];
  m[8] = ramp[4];
}

static uint16_t lineBuf[2][240 * 16];

static void present() {
  auto &d = M5Dial.Display;
  d.startWrite();
  for (int band = 0; band < N / 8; ++band) {
    uint16_t *b = lineBuf[band & 1];
    for (int r = 0; r < 8; ++r) {
      const uint8_t *row = fb + (band * 8 + r) * N;
      uint16_t *l0 = b + r * 2 * 240;
      for (int x = 0; x < N; ++x) l0[2 * x] = l0[2 * x + 1] = PALETTE_BE[row[x]];
      memcpy(l0 + 240, l0, 240 * 2);
    }
    d.pushImageDMA(0, band * 16, 240, 16, (const lgfx::swap565_t *)b);
  }
  d.waitDMA();
  d.endWrite();
}

// ---------------------------------------------------------------------------
// Sound (M5Unified's speaker task crashes on this core, so plain tone())

static void beep(unsigned f, unsigned ms) { tone(BUZZER_PIN, f, ms); }

// ---------------------------------------------------------------------------
// Input: hardware and the serial harness both feed one event struct

struct Input {
  int turn = 0;
  bool press = false, hold = false, tap = false;
  int tx = 0, ty = 0;  // native coords
  bool dump = false, state = false;
};

static long lastEnc = 0;
static bool btnDown = false, holdFired = false;
static uint32_t btnAt = 0;
static bool touchDown = false;
static int touchX0, touchY0, touchX, touchY;
static uint32_t touchAt = 0;
static char serBuf[32];
static int serLen = 0;

static bool readTouch(int &x, int &y) {
  uint8_t reg = 0x02;  // TD_STATUS, P1_XH, P1_XL, P1_YH, P1_YL
  uint8_t buf[5];
  if (lgfx::i2c::transactionWriteRead(TOUCH_I2C_PORT, TOUCH_ADDR, &reg, 1, buf, sizeof buf, TOUCH_FREQ).has_error())
    return false;
  uint8_t points = buf[0] & 0x0F;
  if (points == 0 || points > 5) return false;
  uint8_t event = buf[1] >> 6;
  if (event == 1 || event == 3) return false;
  lgfx::touch_point_t tp;
  tp.x = ((buf[1] & 0x0F) << 8) | buf[2];
  tp.y = ((buf[3] & 0x0F) << 8) | buf[4];
  tp.size = 1;
  tp.id = 0;
  M5Dial.Display.convertRawXY(&tp, 1);
  x = tp.x;
  y = tp.y;
  return true;
}

static void pollSerial(Input &in) {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (serLen < (int)sizeof serBuf - 1) serBuf[serLen++] = c;
      continue;
    }
    serBuf[serLen] = 0;
    serLen = 0;
    switch (serBuf[0]) {
      case '+': in.turn += serBuf[1] ? atoi(serBuf + 1) : 1; break;
      case '-': in.turn -= serBuf[1] ? atoi(serBuf + 1) : 1; break;
      case 'b': in.press = true; break;
      case 'B': in.hold = true; break;
      case 't': {
        int x, y;
        if (sscanf(serBuf + 1, "%d %d", &x, &y) == 2) {
          in.tap = true;
          in.tx = x / 2;
          in.ty = y / 2;
        }
        break;
      }
      case 'd': in.dump = true; break;
      case 's': in.state = true; break;
    }
  }
}

static Input pollInput() {
  Input in;
  uint32_t now = millis();

  long enc = M5Dial.Encoder.read();
  long steps = (enc - lastEnc) / ENC_PER_STEP;
  if (steps) {
    Serial.printf("enc raw %ld -> %ld steps\n", enc - lastEnc, steps);
    lastEnc += steps * ENC_PER_STEP;
    in.turn += steps * ENC_DIR;
  }

  bool b = digitalRead(BUTTON_PIN) == LOW;
  if (b && !btnDown) { btnAt = now; holdFired = false; }
  if (b && !holdFired && now - btnAt > 600) { in.hold = true; holdFired = true; }
  if (!b && btnDown && !holdFired && now - btnAt > 20) in.press = true;
  btnDown = b;

  int x, y;
  if (readTouch(x, y)) {
    if (!touchDown) { touchX0 = x; touchY0 = y; touchAt = now; }
    touchX = x;
    touchY = y;
    touchDown = true;
  } else if (touchDown) {
    touchDown = false;
    int dx = touchX - touchX0, dy = touchY - touchY0;
    if (dx * dx + dy * dy < 30 * 30 && now - touchAt < 700) {
      in.tap = true;
      in.tx = touchX0 / 2;
      in.ty = touchY0 / 2;
    }
  }

  pollSerial(in);
  return in;
}

// ---------------------------------------------------------------------------
// Game state

struct Game {
  int life = 40;
  int poison = 0;
  int cmd[3] = {0, 0, 0};
  bool monarch = false;
};

enum Screen { TITLE, LIFE, MENU, POISON, CMDR, DICE, COIN, VICTORY, DEFEAT };
static const char *SCREEN_NAMES[] = {"title", "life", "menu", "poison", "cmdr", "dice", "coin", "victory", "defeat"};

static Game g;
static Game hist[32];
static int histN = 0;
static Screen screen = TITLE;
static uint32_t screenAt = 0;
static int theme = 3;  // W U B R G

static const uint8_t *THEME_STEPS[5] = {STEPS_W, STEPS_U, STEPS_B, STEPS_R, STEPS_G};
static const uint8_t THEME_ACCENT[5] = {ACCENT_W, ACCENT_U, ACCENT_B, ACCENT_R, ACCENT_G};
static const int THEME_PIP[5] = {ICON_PIP_W, ICON_PIP_U, ICON_PIP_B, ICON_PIP_R, ICON_PIP_G};
static const uint8_t *THEME_RAMP[5] = {RAMP_W, RAMP_U, RAMP_B, RAMP_R, RAMP_G};

// juice
static uint32_t lastChangeAt = 0, popAt = 0, fxDamageAt = 0, fxHealAt = 0;
static int popDir = 0, pendingDelta = 0;
static bool defeatShown = false;

static void go(Screen s) {
  screen = s;
  screenAt = millis();
}

static void pushHistory() {
  if (histN == 32) {
    memmove(hist, hist + 1, sizeof(Game) * 31);
    histN = 31;
  }
  hist[histN++] = g;
}

// Every value change goes through here: batches undo, triggers pop and FX.
static void touchValue(int d, bool fx) {
  uint32_t now = millis();
  if (now - lastChangeAt > BATCH_MS || lastChangeAt == 0) {
    pushHistory();
    pendingDelta = 0;
  }
  lastChangeAt = now;
  popAt = now;
  popDir = d < 0 ? -1 : 1;
  if (fx) {
    pendingDelta += d;
    if (d < 0) fxDamageAt = now;
    else fxHealAt = now;
  }
}

static bool lost() {
  return g.life <= 0 || g.poison >= 10 || g.cmd[0] >= 21 || g.cmd[1] >= 21 || g.cmd[2] >= 21;
}

static void checkDefeat() {
  if (lost()) {
    if (!defeatShown) {
      defeatShown = true;
      beep(220, 400);
      go(DEFEAT);
    }
  } else {
    defeatShown = false;
  }
}

static void changeLife(int d) {
  g.life += d;
  touchValue(d, true);
  beep(d < 0 ? 1600 : 3200, 6);
  checkDefeat();
}

// ---------------------------------------------------------------------------
// Shared screen pieces

static int bgFrame(uint32_t ms, int frames) { return (millis() / ms) % frames; }

static void drawThemeBg() { drawLevels(SWIRL_LV[bgFrame(100, 24)], THEME_STEPS[theme], THEME_ACCENT[theme]); }

// Pop: digits jump up and settle; on loss they also shake sideways.
static void popOffset(int &dx, int &dy) {
  uint32_t t = millis() - popAt;
  dy = t < 160 ? -(int)(4.0f * (1.0f - t / 160.0f) + 0.5f) : 0;
  dx = 0;
  if (popDir < 0 && t < 240) dx = (int)lroundf(2.5f * sinf(t * 0.09f) * (1.0f - t / 240.0f));
}

static const uint8_t *flashRemap(const uint8_t *normal) {
  if (millis() - popAt < 260) return popDir < 0 ? REMAP_RED : REMAP_GREEN;
  return normal;
}

static void drawFx(int cx, int cy) {
  uint32_t now = millis();
  uint32_t t = now - fxDamageAt;
  if (fxDamageAt && t < FX_DAMAGE_N * 50)
    blit(FX_DAMAGE[t / 50], FX_DAMAGE_W, FX_DAMAGE_H, cx - 32, cy - 32, 2);
  t = now - fxHealAt;
  if (fxHealAt && t < 640) blit(FX_HEAL[(t / 80) % FX_HEAL_N], FX_HEAL_W, FX_HEAL_H, cx - 32, cy - 32, 2);
}

// Title / counter header: a 2x icon centred at the top of the dial.
static void drawHeaderIcon(int id) { drawIcon(id, 60 - 16, 5, 2); }

// ---------------------------------------------------------------------------
// Screens

static void screenTitle(const Input &in) {
  drawLevels(SWIRL_LV[bgFrame(100, 24)], STEPS_TITLE, -1);
  blit(ART_TITLE, N, N, 0, 0);
  if (in.press || in.tap) {
    beep(1200, 60);
    go(LIFE);
  }
}

static void screenLife(const Input &in) {
  if (in.turn) changeLife(in.turn);
  if (in.press || in.tap) {
    beep(2000, 20);
    go(MENU);
    return;
  }

  drawThemeBg();
  drawFx(60, 60);
  int dx, dy;
  popOffset(dx, dy);
  const uint8_t *normal = g.life <= 5 ? REMAP_RED : nullptr;  // low-life warning
  drawNumber(g.life, 60 + dx, 36 + dy, flashRemap(normal));

  uint32_t now = millis();
  if (g.monarch) drawIcon(ICON_MONARCH, 52, 9);
  if (pendingDelta && now - lastChangeAt < BATCH_MS) {
    char buf[8];
    snprintf(buf, sizeof buf, "%+d", pendingDelta);
    drawTextC(buf, 60, 25, 1, pendingDelta < 0 ? REMAP_RED : REMAP_GREEN);
  }

  // status row: poison and the worst commander damage
  int maxCmd = max(g.cmd[0], max(g.cmd[1], g.cmd[2]));
  char pbuf[4], cbuf[4];
  snprintf(pbuf, sizeof pbuf, "%d", g.poison);
  snprintf(cbuf, sizeof cbuf, "%d", maxCmd);
  int wP = g.poison ? 17 + textWidth(pbuf) : 0;
  int wC = maxCmd ? 17 + textWidth(cbuf) : 0;
  int total = wP + wC + (wP && wC ? 6 : 0);
  int x = 60 - total / 2;
  if (wP) {
    drawIcon(ICON_POISON, x, 87);
    drawText(pbuf, x + 17, 90, 1, REMAP_GREEN);
    x += wP + 6;
  }
  if (wC) {
    drawIcon(ICON_CMD_DAMAGE, x, 87);
    drawText(cbuf, x + 17, 90);
  }
}

// Menu ------------------------------------------------------------------------

enum Action { A_LIFE, A_POISON, A_CMDR, A_MONARCH, A_D20, A_COIN, A_UNDO, A_THEME, A_VICTORY, A_NEW };
struct Item { int icon; const char *label; Action act; };
static Item ITEMS[] = {
    {ICON_LIFE, "LIFE", A_LIFE},           {ICON_POISON, "POISON", A_POISON},
    {ICON_CMD_DAMAGE, "CMDR DMG", A_CMDR}, {ICON_MONARCH, "MONARCH", A_MONARCH},
    {ICON_D20, "ROLL D20", A_D20},         {ICON_COIN, "FLIP COIN", A_COIN},
    {ICON_UNDO, "UNDO", A_UNDO},           {ICON_PIP_R, "THEME", A_THEME},
    {ICON_EXPERIENCE, "VICTORY", A_VICTORY}, {ICON_TIMER, "NEW GAME", A_NEW},
};
static const int NITEMS = sizeof ITEMS / sizeof ITEMS[0];
static int sel = 0;
static uint32_t menuInputAt = 0;
static int cmdOpp = 0;
static int diceResult = 0, diceShown = 1;
static uint32_t diceTickAt = 0;
static bool coinHeads = true;

static void itemPos(int i, int &x, int &y) {
  float a = -M_PI / 2 + i * 2 * M_PI / NITEMS;
  x = 60 + (int)lroundf(cosf(a) * 44);
  y = 60 + (int)lroundf(sinf(a) * 44);
}

static void startRoll() {
  diceResult = 1 + esp_random() % 20;
  diceTickAt = 0;
  go(DICE);
}

static void startFlip() {
  coinHeads = esp_random() & 1;
  go(COIN);
}

static void activate(Action a) {
  beep(1500, 30);
  switch (a) {
    case A_LIFE: go(LIFE); break;
    case A_POISON: go(POISON); break;
    case A_CMDR: go(CMDR); break;
    case A_MONARCH:
      pushHistory();
      g.monarch = !g.monarch;
      popAt = millis();
      popDir = 1;
      go(LIFE);
      break;
    case A_D20: startRoll(); break;
    case A_COIN: startFlip(); break;
    case A_UNDO:
      if (histN) g = hist[--histN];
      lastChangeAt = 0;
      pendingDelta = 0;
      defeatShown = lost();
      go(LIFE);
      break;
    case A_THEME: theme = (theme + 1) % 5; break;
    case A_VICTORY: go(VICTORY); break;
    case A_NEW:
      g = Game();
      histN = 0;
      pendingDelta = 0;
      lastChangeAt = 0;
      defeatShown = false;
      go(TITLE);
      break;
  }
}

static void screenMenu(const Input &in) {
  uint32_t now = millis();
  if (in.turn || in.press || in.tap || menuInputAt < screenAt) menuInputAt = now;
  if (in.turn) {
    sel = ((sel + in.turn) % NITEMS + NITEMS) % NITEMS;
    beep(2600, 4);
  }
  ITEMS[7].icon = THEME_PIP[theme];

  if (in.tap) {
    int best = -1, bestD = 14 * 14;
    for (int i = 0; i < NITEMS; ++i) {
      int x, y;
      itemPos(i, x, y);
      int d = (x - in.tx) * (x - in.tx) + (y - in.ty) * (y - in.ty);
      if (d < bestD) { bestD = d; best = i; }
    }
    if (best >= 0) sel = best;
    if (best >= 0 || (in.tx - 60) * (in.tx - 60) + (in.ty - 60) * (in.ty - 60) < 30 * 30) {
      activate(ITEMS[sel].act);
      return;
    }
  }
  if (in.press) {
    activate(ITEMS[sel].act);
    return;
  }
  if (now - menuInputAt > 10000) go(LIFE);

  drawThemeBg();
  const uint8_t *ramp = THEME_RAMP[theme];
  for (int i = 0; i < NITEMS; ++i) {
    int x, y;
    itemPos(i, x, y);
    if (i == sel) {
      fillCircle(x, y, 11, OUTLINE);
      fillCircle(x, y, 10, ramp[3]);
      drawIcon(ITEMS[i].icon, x - 8, y - 9);
    } else {
      drawIcon(ITEMS[i].icon, x - 8, y - 8);
    }
  }
  drawIcon(ITEMS[sel].icon, 60 - 16, 34, 2);
  char label[16];
  if (ITEMS[sel].act == A_MONARCH) snprintf(label, sizeof label, "MONARCH %s", g.monarch ? "ON" : "OFF");
  else snprintf(label, sizeof label, "%s", ITEMS[sel].label);
  drawTextC(label, 60, 70);
}

// Counter sub-screens -----------------------------------------------------------

static void counterScreen(int icon, int value, const char *label, const uint8_t *normal) {
  drawThemeBg();
  drawHeaderIcon(icon);
  int dx, dy;
  popOffset(dx, dy);
  drawNumber(value, 60 + dx, 40 + dy, flashRemap(normal));
  drawTextC(label, 60, 92);
}

static void screenPoison(const Input &in) {
  if (in.turn) {
    int before = g.poison;
    g.poison = max(0, g.poison + in.turn);
    if (g.poison != before) {
      touchValue(g.poison - before, false);
      beep(in.turn > 0 ? 900 : 2400, 6);
      checkDefeat();
      if (screen != POISON) return;
    }
  }
  if (in.press || in.hold) { go(LIFE); return; }
  counterScreen(ICON_POISON, g.poison, "POISON", REMAP_GREEN);
}

static void screenCmdr(const Input &in) {
  if (in.tap) {
    cmdOpp = (cmdOpp + 1) % 3;
    beep(2000, 10);
  }
  if (in.turn) {
    int before = g.cmd[cmdOpp];
    g.cmd[cmdOpp] = max(0, g.cmd[cmdOpp] + in.turn);
    int d = g.cmd[cmdOpp] - before;
    if (d) {
      g.life -= d;  // commander damage is also life loss
      touchValue(-d, true);
      beep(d > 0 ? 1600 : 3200, 6);
      checkDefeat();
      if (screen != CMDR) return;
    }
  }
  if (in.press || in.hold) { go(LIFE); return; }
  char label[16];
  snprintf(label, sizeof label, "FROM OPP %d", cmdOpp + 1);
  counterScreen(ICON_CMD_DAMAGE, g.cmd[cmdOpp], label, nullptr);
  char lifeBuf[12];
  snprintf(lifeBuf, sizeof lifeBuf, "LIFE %d", g.life);
  drawTextC(lifeBuf, 60, 104, 1, REMAP_RED);
}

static void screenDice(const Input &in) {
  if (in.press || in.hold) { go(LIFE); return; }
  if (in.turn || in.tap) startRoll();
  uint32_t t = millis() - screenAt;
  bool rolling = t < 700;
  if (rolling && millis() - diceTickAt > 60) {
    diceTickAt = millis();
    int r;
    do r = 1 + esp_random() % 20; while (r == diceShown);
    diceShown = r;
    beep(2800 + (esp_random() % 800), 4);
  }
  if (!rolling && diceShown != diceResult) {
    diceShown = diceResult;
    popAt = millis();
    popDir = diceResult == 1 ? -1 : 1;
    if (diceResult == 20) { fxHealAt = millis(); beep(3600, 120); }
    else if (diceResult == 1) { fxDamageAt = millis(); beep(300, 200); }
    else beep(1800, 40);
  }

  drawThemeBg();
  drawHeaderIcon(ICON_D20);
  if (!rolling) drawFx(60, 64);
  int dx = rolling ? (int)(esp_random() % 5) - 2 : 0, dy = 0;
  if (!rolling) { int ddx; popOffset(ddx, dy); dx = ddx; }
  const uint8_t *rm = nullptr;
  if (!rolling && diceResult == 20) rm = REMAP_GOLD;
  if (!rolling && diceResult == 1) rm = REMAP_RED;
  drawNumber(diceShown, 60 + dx, 40 + dy, rm);
  drawTextC(rolling ? "ROLLING" : (diceResult == 20 ? "NAT 20!" : (diceResult == 1 ? "OUCH" : "D20")), 60, 92);
}

static void screenCoin(const Input &in) {
  if (in.press || in.hold) { go(LIFE); return; }
  if (in.turn || in.tap) startFlip();
  uint32_t t = millis() - screenAt;
  const int spinFrames = 24;  // two full turns
  int frame;
  bool spinning = t < spinFrames * 45u;
  if (spinning) {
    frame = (t / 45) % 12;
    static int lastFrame = -1;
    if (frame != lastFrame && frame % 6 == 0) beep(2400, 3);
    lastFrame = frame;
  } else {
    frame = coinHeads ? 12 : 13;
    if (t < spinFrames * 45u + 40) beep(coinHeads ? 2600 : 1400, 60);
  }

  drawThemeBg();
  int bounce = spinning ? -(int)(18 * sinf(M_PI * t / (spinFrames * 45.0f))) : 0;
  blit(FX_COIN[frame], FX_COIN_W, FX_COIN_H, 60 - 32, 20 + bounce, 4);
  if (!spinning) drawTextC(coinHeads ? "HEADS" : "TAILS", 60, 88, 2, coinHeads ? REMAP_GOLD : nullptr);
}

static void screenVictory(const Input &in) {
  if (in.press || in.tap || in.hold) { go(LIFE); return; }
  drawLevels(RAYS_LV[bgFrame(80, 12)], STEPS_VICTORY, -1);
  blit(ART_VICTORY, N, N, 0, 0);
}

static void screenDefeat(const Input &in) {
  if (in.press || in.tap || in.hold) { go(LIFE); return; }
  drawLevels(SWIRL_LV[bgFrame(120, 24)], STEPS_DEFEAT, -1);
  blit(ART_DEFEAT, N, N, 0, 0);
}

// ---------------------------------------------------------------------------

static void dumpFramebuffer() {
  Serial.setTxTimeoutMs(2000);
  Serial.print("FB120\n");
  Serial.write(fb, sizeof fb);
  Serial.print("\nEND\n");
  Serial.flush();
  Serial.setTxTimeoutMs(0);
}

void setup() {
  auto cfg = M5.config();
  cfg.internal_spk = false;  // M5Unified's spk_task overflows its stack and boot-loops the Dial
  M5Dial.begin(cfg, true /*encoder*/, false /*RFID*/);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never block the render loop on an unread USB port
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lgfx::i2c::init(TOUCH_I2C_PORT, 11, 12);

  makeRemap(REMAP_RED, RAMP_R);
  makeRemap(REMAP_GREEN, RAMP_G);
  makeRemap(REMAP_GOLD, RAMP_W);
  makeRemap(REMAP_VIOLET, RAMP_B);

  M5Dial.Display.setBrightness(160);
  lastEnc = M5Dial.Encoder.read();
  go(TITLE);
  beep(2000, 60);
  Serial.println("lifecounter: ready");
}

static uint32_t fpsFrames = 0, fpsAt = 0;
static float fps = 0;

void loop() {
  Input in = pollInput();
  // Holding the knob always returns to the life total.
  if (in.hold && screen != LIFE && screen != TITLE) {
    beep(900, 40);
    go(LIFE);
    in = Input{.dump = in.dump, .state = in.state};
  }

  switch (screen) {
    case TITLE: screenTitle(in); break;
    case LIFE: screenLife(in); break;
    case MENU: screenMenu(in); break;
    case POISON: screenPoison(in); break;
    case CMDR: screenCmdr(in); break;
    case DICE: screenDice(in); break;
    case COIN: screenCoin(in); break;
    case VICTORY: screenVictory(in); break;
    case DEFEAT: screenDefeat(in); break;
  }
  present();
  if (++fpsFrames == 60) {
    uint32_t now = millis();
    fps = 60000.0f / (now - fpsAt);
    fpsAt = now;
    fpsFrames = 0;
  }

  if (in.dump) dumpFramebuffer();
  if (in.state)
    Serial.printf("state screen=%s life=%d poison=%d cmd=%d,%d,%d monarch=%d theme=%d sel=%d hist=%d fps=%.1f\n",
                  SCREEN_NAMES[screen], g.life, g.poison, g.cmd[0], g.cmd[1], g.cmd[2], g.monarch, theme, sel,
                  histN, fps);
}
