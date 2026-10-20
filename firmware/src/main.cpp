// Life Dial: a Balatro-flavoured MTG life counter for 2-8 players on one
// M5Stack Dial. See ../../docs/UX_V2.md for the UX; gfx.* renders, game.* holds the
// table, audio.* plays music and effects.
//
// Overview picks a player; PLAYER edits a focused counter. Commander damage
// previews amount and source before DEAL. HOLD unlocks the PLAYER hand;
// its MULT chip sets the editing step (x1 / x5 / x10).
// Serial test harness (115200): "+n" "-n" turn, "*n" turn, "b" press, "B" hold,
// "t x y" tap (device px), "d" dump framebuffer, "s" print state.
#include <M5Dial.h>

#include "assets_gen.h"
#include "audio.h"
#include "game.h"
#include "gfx.h"
#include "encoder.h"
#include "ui.h"

using namespace gfx;
using game::t;

static const int BUZZER_PIN = 3;
static const int BUTTON_PIN = 42;  // knob press, active low
static const int TOUCH_I2C_PORT = 1;
static const int TOUCH_ADDR = 0x38;
static const uint32_t TOUCH_FREQ = 400000;
static const int ENC_DIR = 1;       // clockwise = up

// ---------------------------------------------------------------------------
// Input: hardware and the serial harness feed one event struct

struct Input {
  int turn = 0;
  bool press = false, hold = false, tap = false;
  int tx = 0, ty = 0;  // native (120px) coords
  bool dump = false, state = false;
};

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
      case '*': in.turn += atoi(serBuf + 1); break;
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

  bool b = digitalRead(BUTTON_PIN) == LOW;
  if (b && !btnDown) {
    btnAt = now;
    holdFired = false;
  }

  int steps = encoder::read();
  in.turn += steps * ENC_DIR * (game::settings.knobReverse ? -1 : 1);

  if (b && !holdFired && now - btnAt > 700) {
    in.hold = true;
    holdFired = true;
  }
  if (!b && btnDown && !holdFired && now - btnAt > 20) in.press = true;
  btnDown = b;

  int x, y;
  if (readTouch(x, y)) {
    if (!touchDown) {
      touchX0 = x;
      touchY0 = y;
      touchAt = now;
    }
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
// Screen state and juice

enum Screen { TITLE, SETUP_PLAYERS, SETUP_LIFE, STARTER, OVERVIEW, PLAYER, MORE, TMENU,
              SETTINGS, CONTROLS, CMDR_AMOUNT, CMDR_SOURCE, DICE, COIN, ELIM, VICTORY };
static const char *SCREEN_NAMES[] = {"title", "players", "life", "starter", "overview", "player", "more",
                                    "tmenu", "settings", "controls", "cmdr_amount", "cmdr_source",
                                    "dice", "coin", "elim", "victory"};

static Screen screen = TITLE;
static uint32_t screenAt = 0;
static uint32_t lastInputAt = 0;
static int sel = 0;              // selected seat
static int shown[game::MAXP];    // rolling life display
static uint32_t rollAt = 0;
static int focus = -1;  // -1 = life, otherwise game::Counter
static bool pickMode = false;
static int pickCursor = 1;  // hand slot; commander damage on each unlock
static int cmdAmount = 1, cmdSrc = -1;
static int8_t lastCmdSrc[game::MAXP];
static int swordSeat = -1;
static uint32_t swordAt = 0;
static Screen controlsBack = TITLE;
static bool tipDismissed = false;

static uint32_t popAt = 0, fxDamageAt = 0, fxHealAt = 0, seatPopAt[game::MAXP];
static int popDir = 0;
static int batchSeat = -1, batchDelta = 0, streak = 0, streakDir = 0;
static bool bigHit = false;
static const uint8_t *healRemap = nullptr;  // sparkle tint (green, or gold for crits)

static uint8_t elimMask = 0;
static int elimSeat = -1;
static bool victoryShown = false;

// Signed so a lastInputAt stamped after a caller's `now` reads as 0, not ~49 days.
static bool idleFor(uint32_t ms) { return (int32_t)(millis() - lastInputAt) > (int32_t)ms; }

static void go(Screen s) {
  if (screen != s) { game::endBatch(); tipDismissed = false; pickMode = false; }
  screen = s;
  screenAt = millis();
  lastInputAt = screenAt;
}

static uint8_t REMAP_SPARK_GOLD[64], REMAP_STAR_GOLD[64], REMAP_DESAT[64], REMAP_BOLT_RED[64];

static void initRemaps() {
  for (int i = 0; i < 64; ++i) REMAP_SPARK_GOLD[i] = REMAP_STAR_GOLD[i] = REMAP_DESAT[i] = i;
  // heal sparkle (greens) -> gold, experience star (violets) -> gold
  REMAP_SPARK_GOLD[20] = 25; REMAP_SPARK_GOLD[21] = 26; REMAP_SPARK_GOLD[22] = 27; REMAP_SPARK_GOLD[23] = 28;
  REMAP_STAR_GOLD[29] = 25; REMAP_STAR_GOLD[30] = 26; REMAP_STAR_GOLD[31] = 27;
  for (int i = 0; i < 64; ++i) REMAP_BOLT_RED[i] = i;
  for (int i = 0; i < 5; ++i) REMAP_BOLT_RED[24 + i] = 9 + i;
  // desaturate: every color to the neutral ramp by luminance
  static const uint8_t grays[] = {SHADOW, OUTLINE, DARK, MID, GRAY, LIGHT, PALE, CREAM};
  for (int i = 1; i < (int)(sizeof PALETTE_BE / 2); ++i) {
    uint16_t v = (PALETTE_BE[i] >> 8) | (PALETTE_BE[i] << 8);
    int lum = ((v >> 11) * 2 * 30 + ((v >> 5) & 63) * 59 + (v & 31) * 2 * 11) / 63;  // 0..100
    REMAP_DESAT[i] = grays[min(7, lum * 8 / 101)];
  }
}

// Cached mockup geometry; no trigonometry while drawing seat or menu rings.
static int seatAt(int x, int y, int n) { return ui::seatHit(x, y, n); }
static bool inCenter(const Input &in, int r = 30) {
  return (in.tx - 60) * (in.tx - 60) + (in.ty - 60) * (in.ty - 60) < r * r;
}

static int sgn(int v) { return (v > 0) - (v < 0); }

// Spring-ish pop: jumps up, overshoots a little, settles.
static int popLift(uint32_t since, float amp) {
  if (since > 320) return 0;
  float k = since / 320.0f;
  return (int)lroundf(-amp * expf(-5 * k) * cosf(k * 9.5f));
}

static int bob(int phase) { return (int)lroundf(sinf(millis() * 0.0026f + phase * 0.9f)); }

static void bgSeat(int seat) {
  uint8_t steps[6];
  seatSteps(seat, steps);
  levels(SWIRL_LV[(millis() / 100) % 24], steps, seatRamp(seat)[1]);
}

static void drawFx(int cx, int cy) {
  uint32_t now = millis();
  uint32_t dt = now - fxDamageAt;
  if (fxDamageAt && dt < FX_DAMAGE_N * 50)
    blit(FX_DAMAGE[dt / 50], FX_DAMAGE_W, FX_DAMAGE_H, cx - 32, cy - 32, 2);
  dt = now - fxHealAt;
  if (fxHealAt && dt < 640)
    blit(FX_HEAL[(dt / 80) % FX_HEAL_N], FX_HEAL_W, FX_HEAL_H, cx - 32, cy - 32, 2, healRemap);
}

// Balatro's red step badge stays visible while an editing multiplier is set.
static bool multVisible() { return game::settings.multStep > 1; }
static void drawMultChip(int x, int y) {
  char buf[6];
  snprintf(buf, sizeof buf, "X%d", game::settings.multStep);
  int w = textWidth(buf) + 4, h = 12;
  for (int j = -1; j <= h; ++j)
    for (int i = -1; i <= w; ++i) {
      bool corner = (i <= 0 || i >= w - 1) && (j <= 0 || j >= h - 1);
      if (!corner) px(x + i, y + j, (i < 0 || j < 0 || i >= w || j >= h) ? OUTLINE : (j >= h - 3 ? 10 : 11));
    }
  text(buf, x + 2, y + 1);
}

static const uint8_t *flashRemap(const uint8_t *normal) {
  if (millis() - popAt < 260) return popDir < 0 ? REMAP_RED : REMAP_GREEN;
  return normal;
}

// ---------------------------------------------------------------------------
// Game events

static void checkEliminations() {
  if (screen == ELIM) return;
  for (int p = 0; p < t.players; ++p) {
    bool d = game::dead(p);
    uint8_t bit = 1 << p;
    if (d && !(elimMask & bit)) {
      elimMask |= bit;
      elimSeat = p;
      audio::sfx(audio::SFX_DEFEAT);
      shake(6, 600);
      go(ELIM);
      return;
    }
    if (!d) elimMask &= ~bit;
  }
  if (game::alive() > 1) victoryShown = false;
}

static void resyncAfterUndo() {
  elimMask = 0;
  for (int p = 0; p < t.players; ++p) {
    if (game::dead(p)) elimMask |= 1 << p;
  }
  victoryShown = game::alive() <= 1;
  batchSeat = -1;
  batchDelta = 0;
}

// Every knob click on a life total goes through here: one click fires the
// whole Balatro stack (pop, flash, particles, shake, pitch-laddered note).
static void changeLife(int p, int d, bool sound = true) {
  if (!d) return;
  if (batchSeat != p) game::endBatch();  // each player's swing is its own undo step
  bool fresh = game::beginChange();
  if (fresh || batchSeat != p) {
    batchSeat = p;
    batchDelta = 0;
    streak = 0;
    bigHit = false;
  }
  if (sgn(d) != streakDir) streak = 0;
  streakDir = sgn(d);
  t.life[p] += d;
  shown[p] = t.life[p];
  batchDelta += d;
  uint32_t now = millis();
  popAt = now;
  popDir = sgn(d);
  seatPopAt[p] = now;
  if (d < 0) {
    fxDamageAt = now;
    shake(min(6.0f, 1.5f + abs(batchDelta) * 0.35f), 220);
    if (sound) audio::sfx(audio::SFX_STEP_DOWN, streak);
  } else {
    fxHealAt = now;
    healRemap = nullptr;
    if (sound) audio::sfx(audio::SFX_STEP_UP, streak);
  }
  streak += abs(d);
  if (abs(batchDelta) >= 7 && !bigHit) {
    bigHit = true;
    if (batchDelta < 0) {
      audio::sfx(audio::SFX_BIG_HIT);
      shake(8, 550);
    } else {
      audio::sfx(audio::SFX_CRIT_HIGH);
      healRemap = REMAP_SPARK_GOLD;
    }
  }
  checkEliminations();
}

// Seat rings show life on OVERVIEW and names on CMDR_SOURCE.
static void drawSeats(int highlight, bool names = false, int disabled = -1) {
  uint32_t now = millis();
  int r = t.players >= 7 ? 8 : 9;
  for (int p = 0; p < t.players; ++p) {
    ui::Point pos = ui::seatPos(p, t.players);
    bool flat = p == disabled;
    ui::chip(pos, r, seatRamp(p), p == highlight, flat);
    bool cue = !flat && game::settings.hints != game::HINTS_OFF && idleFor(3000) &&
               (now / 300) % 12 == (unsigned)p;
    int bounce = cue || (p == highlight && seatPopAt[p] && now - seatPopAt[p] < 240) ? -1 : 0;
    if (!names && swordSeat == p && swordAt && now - swordAt < 1500) {
      icon(ICON_CMD_DAMAGE, pos.x - 8, pos.y - 8 + bounce);
    } else if (!names && game::dead(p)) {
      icon(ICON_DEFEATED, pos.x - 8, pos.y - 8);
    } else {
      char buf[8];
      if (names) snprintf(buf, sizeof buf, "P%d", p + 1);
      else snprintf(buf, sizeof buf, "%d", shown[p]);
      // Three-digit seat totals use a compact font advance to stay inside the chip.
      int len = strlen(buf), advance = len > 2 ? max(2, (2 * r - 5) / len) : 6;
      int w = (len - 1) * advance + 7;
      for (int i = 0; i < len; ++i) {
        char ch[2] = {buf[i], 0};
        text(ch, pos.x - w / 2 + i * advance, pos.y - 4 + bounce, 1, flat ? REMAP_GRAY : nullptr);
      }
    }
  }
}

static void seatLabel(int p, int cx, int y, int scale = 1) {
  char buf[12];
  snprintf(buf, sizeof buf, "P%d", p + 1);
  textC(buf, cx, y, scale, seatRemap(p));
}

// ---------------------------------------------------------------------------
// Ring menus

struct RingItem {
  int icon;
  const uint8_t *remap;
};

static void ringPos(int i, int n, int &x, int &y) {
  ui::Point p = ui::menuPos(i, n);
  x = p.x;
  y = p.y;
}
static int ringHit(const Input &in, int n) { return ui::menuHit(in.tx, in.ty, n); }
static uint32_t ringMovedAt = 0;

static void drawRing(const RingItem *items, int n, int cur, const uint8_t *) {
  for (int i = 0; i < n; ++i)
    ui::chipIcon(ui::menuPos(i, n), n >= 10 ? 8 : 9, items[i].icon, i == cur,
                 items[i].remap, ringMovedAt, game::settings.hints == game::HINTS_OFF ? millis() : lastInputAt, i);
  // Icon fits between the top chip and the label at y=58.
  if (n == 6 || n == 10) ui::menuIcon(items[cur].icon, items[cur].remap);
  else icon(items[cur].icon, 44, 26, 2, items[cur].remap);
}

// Shared ring-menu input: returns index activated, or -1.
static int ringInput(const Input &in, int n, int &cur) {
  if (in.turn) {
    cur = ((cur + in.turn) % n + n) % n;
    ringMovedAt = millis();
    audio::sfx(audio::SFX_MOVE);
  }
  if (in.tap) {
    int hit = ringHit(in, n);
    if (hit >= 0) {
      cur = hit;
      ringMovedAt = millis();
      return cur;
    }
  }
  if (in.press) return cur;
  return -1;
}

// ---------------------------------------------------------------------------
// Screens

static int setupPlayers = 4;
static const int LIFE_OPTIONS[] = {20, 25, 30, 40};
static int lifeOpt = 3;

static void startRoulette();

static void screenTitle(const Input &in) {
  audio::setMood(2);
  if (in.hold) {
    audio::sfx(audio::SFX_SELECT);
    setupPlayers = t.started ? t.players : 4;
    go(SETUP_PLAYERS);
    return;
  }
  if (in.press || in.tap || in.turn) {
    audio::sfx(audio::SFX_SELECT);
    if (t.started) go(OVERVIEW);
    else go(SETUP_PLAYERS);
    return;
  }
  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, -1);
  blit(ART_TITLE, N, N, 0, 0);
  if (t.started && (millis() / 600) % 2) textC("HOLD=NEW", 60, 104, 1, REMAP_GOLD);
}

static void screenSetupPlayers(const Input &in) {
  audio::setMood(2);
  if (in.turn) {
    int before = setupPlayers;
    setupPlayers = constrain(setupPlayers + in.turn, 2, game::MAXP);
    if (setupPlayers != before) {
      popAt = millis();
      popDir = 1;
      if (setupPlayers > before) seatPopAt[setupPlayers - 1] = millis();
      audio::sfx(audio::SFX_STEP_UP, setupPlayers - 2);
    }
  }
  if (in.hold) {
    go(TITLE);
    return;
  }
  if (in.press || (in.tap && inCenter(in))) {
    audio::sfx(audio::SFX_SELECT);
    go(SETUP_LIFE);
    return;
  }
  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, 29);
  // Preview the ring at the chosen size, in the same v2 seat layout as the game.
  for (int p = 0; p < setupPlayers; ++p) {
    ui::Point c = ui::seatPos(p, setupPlayers);
    int y = c.y + popLift(millis() - seatPopAt[p], 2);  // bounce in place, never into the bezel
    int r = setupPlayers >= 7 ? 8 : 9;
    fillCircle(c.x, y + 2, r + 1, SHADOW);
    fillCircle(c.x, y, r + 1, OUTLINE);
    fillCircle(c.x, y, r, seatRamp(p)[1]);
    fillCircle(c.x - 1, y - 1, r - 3, seatRamp(p)[2]);
    char buf[3];
    snprintf(buf, sizeof buf, "%d", p + 1);
    textC(buf, c.x, y - 4);
  }
  // MD digits + label underneath fit inside every seat count (the top gap is only ~13 px at 8)
  number(setupPlayers, 60, 32 + popLift(millis() - popAt, 4), MD);
  textC("PLAYERS", 60, 72, 1, REMAP_GOLD);
}

static void screenSetupLife(const Input &in) {
  audio::setMood(2);
  if (in.turn) {
    lifeOpt = ((lifeOpt + in.turn) % 4 + 4) % 4;
    popAt = millis();
    popDir = 1;
    audio::sfx(audio::SFX_MOVE);
  }
  if (in.hold) {
    go(SETUP_PLAYERS);
    return;
  }
  if (in.press || in.tap) {
    game::newTable(setupPlayers, LIFE_OPTIONS[lifeOpt]);
    for (int p = 0; p < game::MAXP; ++p) shown[p] = t.life[p];
    memset(lastCmdSrc, -1, sizeof lastCmdSrc);
    swordAt = 0;
    batchSeat = -1;
    elimMask = 0;
    victoryShown = false;
    sel = 0;
    audio::sfx(audio::SFX_SELECT);
    startRoulette();
    return;
  }
  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, 29);
  number(LIFE_OPTIONS[lifeOpt], 60, 32 + popLift(millis() - popAt, 4), BIG);
  textC("STARTING LIFE", 60, 86);
  // option pips
  for (int i = 0; i < 4; ++i) fillCircle(45 + i * 10, 100, i == lifeOpt ? 3 : 2, i == lifeOpt ? CREAM : MID);
}

// Who-starts roulette: the highlight races around the seats, decelerating,
// and lands on a pre-chosen winner (anticipation, then fanfare).
static int rCur, rWinner, rStepsLeft;
static float rInterval;
static uint32_t rNextAt, rDoneAt;
static bool rDone;

static int prevAlive(int from) {
  for (int i = 1; i <= t.players; ++i) {
    int p = (from - i + t.players) % t.players;
    if (!game::dead(p)) return p;
  }
  return from;
}

static void startRoulette() {
  int candidates[game::MAXP], n = 0;
  for (int p = 0; p < t.players; ++p)
    if (!game::dead(p)) candidates[n++] = p;
  rWinner = n ? candidates[esp_random() % n] : 0;
  int k = 0;
  for (float iv = 35; iv < 420; iv *= 1.12f) ++k;
  k += (esp_random() % 3);  // vary the length a little
  rCur = rWinner;
  for (int i = 0; i < k; ++i) rCur = prevAlive(rCur);
  rStepsLeft = k;
  rInterval = 35;
  rNextAt = millis() + 300;
  rDone = false;
  go(STARTER);
}

static void screenStarter(const Input &in) {
  audio::setMood(2);
  uint32_t now = millis();
  if (!rDone && now >= rNextAt) {
    if (rStepsLeft > 0) {
      rCur = game::nextAlive(rCur);
      --rStepsLeft;
      seatPopAt[rCur] = now;
      audio::sfx(audio::SFX_ROULETTE_TICK, min(12, (int)(rInterval / 40)));
      rInterval *= 1.12f;
      rNextAt = now + (uint32_t)rInterval;
    } else {
      rDone = true;
      rDoneAt = now;
      t.starter = rWinner;
      t.started = true;
      game::markDirty();
      sel = rWinner;
      fxHealAt = now;
      healRemap = REMAP_SPARK_GOLD;
      popAt = now;
      popDir = 1;
      shake(4, 400);
      audio::sfx(audio::SFX_FANFARE);
    }
  }
  if (rDone && now - rDoneAt > 400 && (in.press || in.tap || in.hold)) {
    audio::sfx(audio::SFX_SELECT);
    go(OVERVIEW);
    return;
  }
  bgSeat(rCur);
  drawSeats(rCur);
  if (!rDone) {
    textC("WHO", 60, 48);
    textC("STARTS?", 60, 60);
  } else {
    drawFx(60, 56);
    seatLabel(rWinner, 60, 36 + popLift(now - popAt, 5), 3);
    textC("FIRST!", 60, 70, 1, REMAP_GOLD);
  }
}

// First visits consume one input to dismiss their tutorial, then stay learned.
enum Tip { TIP_OVERVIEW = 1, TIP_PLAYER = 2, TIP_SOURCE = 4 };
static bool tipVisible(uint8_t bit) {
  return game::settings.hints != game::HINTS_OFF && !tipDismissed &&
         (game::settings.hints == game::HINTS_ON || !(game::settings.tipsSeen & bit));
}
static bool tipInput(uint8_t bit, const Input &in) {
  if (!tipVisible(bit)) return false;
  if (in.turn || in.press || in.hold || in.tap) {
    tipDismissed = true;
    game::settings.tipsSeen |= bit;
    game::saveSettings();
    lastInputAt = millis();
  }
  return true;
}
static void drawTip(uint8_t bit) {
  if (!tipVisible(bit)) return;
  static const char *keys[] = {"TURN", "PRESS", "TAP"};
  static const char *overview[] = {"PICK", "OPEN", "A SEAT"};
  static const char *playerKeys[] = {"TURN", "HOLD", "PRESS"};
  static const char *player[] = {"LIFE", "MORE", "DONE"};
  static const char *source[] = {"PICK", "DEAL"};
  ui::tooltip(bit == TIP_PLAYER ? playerKeys : keys, bit == TIP_OVERVIEW ? overview : bit == TIP_PLAYER ? player : source,
              bit == TIP_SOURCE ? 2 : 3);
}
static void openPlayer() {
  focus = -1;
  audio::sfx(audio::SFX_SELECT);
  go(PLAYER);
}
static void rollLife(uint32_t now) {
  if (now - rollAt <= 30) return;
  rollAt = now;
  for (int p = 0; p < t.players; ++p)
    if (shown[p] != t.life[p]) shown[p] += sgn(t.life[p] - shown[p]);
}
static void lifeJuice(int y) {
  uint32_t now = millis();
  bool onFire = batchSeat == sel && abs(batchDelta) >= 7 && now - popAt < 1500;
  if (onFire) blit(FX_FIRE[(now / 70) % FX_FIRE_N], FX_FIRE_W, FX_FIRE_H, 20, y + 39 - FX_FIRE_H);
  drawFx(60, y + 18);
}

// Overview: knob selects a seat; life never changes here.
static void screenOverview(const Input &raw) {
  uint32_t now = millis();
  Input in = tipInput(TIP_OVERVIEW, raw) ? Input{} : raw;
  bool danger = false;
  for (int p = 0; p < t.players; ++p) danger |= !game::dead(p) && t.life[p] <= 5;
  audio::setMood(danger ? 1 : 0);
  if (in.turn) {
    sel = ((sel + in.turn) % t.players + t.players) % t.players;
    seatPopAt[sel] = now;
    audio::sfx(audio::SFX_MOVE);
  }
  if (in.tap) {
    int hit = seatAt(in.tx, in.ty, t.players);
    if (hit >= 0) { sel = hit; openPlayer(); return; }
  }
  if (in.press) { openPlayer(); return; }
  if (in.hold) { go(TMENU); return; }
  rollLife(now);
  bgSeat(sel);
  drawSeats(sel);
  seatLabel(sel, 60, 30);
  int y = 43 + popLift(now - popAt, 3);
  lifeJuice(y);
  const uint8_t *rm = game::dead(sel) ? REMAP_GRAY : t.life[sel] <= 5 ? REMAP_RED : nullptr;
  if (batchSeat == sel && (now - popAt < 1500 || shown[sel] != t.life[sel])) rm = popDir < 0 ? REMAP_RED : flashRemap(rm);
  ui::number(shown[sel], y, rm, 55);
  drawTip(TIP_OVERVIEW);
}

// PLAYER keeps one focused counter, with the seven fixed bottom-arc chips.
static const int COUNTER_ICONS[] = {ICON_POISON, ICON_ENERGY, ICON_EXPERIENCE, ICON_RAD};
static int focusedChip() { return focus == -1 ? 0 : focus == game::POISON ? 2 : 6; }
static void toggleHolder(int8_t &holder) {
  game::endBatch();
  game::beginChange();
  bool taking = holder != sel;
  holder = taking ? sel : -1;
  game::endBatch();
  audio::sfx(taking ? audio::SFX_CROWN : audio::SFX_TOGGLE_OFF);
  if (taking) { fxHealAt = millis(); healRemap = REMAP_SPARK_GOLD; shake(3, 250); }
  ringMovedAt = millis();
}
// Touch and PICK presses use exactly the same hand actions.
static void activateHand(int slot) {
  switch (slot) {
    case 0: game::endBatch(); focus = -1; pickMode = false; ringMovedAt = millis(); break;
    case 1:
      cmdAmount = 1;
      cmdSrc = lastCmdSrc[sel];
      if (cmdSrc < 0 || cmdSrc == sel || cmdSrc >= t.players) cmdSrc = (sel + 1) % t.players;
      go(CMDR_AMOUNT);
      break;
    case 2: game::endBatch(); focus = game::POISON; pickMode = false; ringMovedAt = millis(); break;
    case 3: go(OVERVIEW); break;
    case 4:
      game::endBatch();
      game::settings.multStep = game::settings.multStep == 1 ? 5 : game::settings.multStep == 5 ? 10 : 1;
      game::saveSettings();
      ringMovedAt = millis();
      audio::sfx(audio::SFX_TOGGLE_ON);
      break;
    case 5: toggleHolder(t.monarch); break;
    case 6: go(MORE); break;
  }
}
static void screenPlayer(const Input &raw) {
  uint32_t now = millis();
  Input in = tipInput(TIP_PLAYER, raw) ? Input{} : raw;
  audio::setMood(t.life[sel] <= 5 ? 1 : 0);
  if (in.turn || in.tap || in.press || in.hold) lastInputAt = now;
  if (in.hold || (!tipVisible(TIP_PLAYER) && idleFor(6000))) {
    game::endBatch();
    if (pickMode) {
      pickMode = false;
      lastInputAt = now;  // start a fresh EDIT idle period
    } else if (in.hold) {
      pickMode = true;
      pickCursor = 1;
      ringMovedAt = now;
      audio::sfx(audio::SFX_SELECT);
    } else {
      go(OVERVIEW);
      return;
    }
  }
  if (in.press) {
    if (!pickMode) { go(OVERVIEW); return; }
    activateHand(pickCursor);
    if (screen != PLAYER) return;
  }
  if (in.turn) {
    if (pickMode) {
      pickCursor = ((pickCursor + in.turn) % 7 + 7) % 7;
      ringMovedAt = now;
      audio::sfx(audio::SFX_MOVE);
    } else {
      int delta = in.turn * game::settings.multStep;
      if (focus < 0) changeLife(sel, constrain((int)t.life[sel] + delta, -32768, 32767) - t.life[sel]);
      else {
        uint8_t &v = t.ctr[focus][sel];
        int nv = constrain((int)v + delta, 0, 99);
        if (nv != v) {
          if (game::beginChange()) streak = 0;
          if (sgn(delta) != streakDir) streak = 0;
          streakDir = sgn(delta);
          v = nv;
          popAt = now;
          popDir = focus == game::POISON ? -sgn(delta) : sgn(delta);
          audio::sfx(delta > 0 ? audio::SFX_STEP_UP : audio::SFX_STEP_DOWN, streak++);
          if (focus == game::POISON && delta > 0) shake(1.5f + v * 0.3f, 200);
          checkEliminations();
        }
      }
      if (screen != PLAYER) return;
    }
  }
  if (in.tap) {
    int hit = ui::handHit(in.tx, in.ty, pickMode ? pickCursor : focusedChip());
    if (hit >= 0) {
      if (pickMode) pickCursor = hit;
      activateHand(hit);
      if (screen != PLAYER) return;
    }
  }
  bgSeat(sel);
  if (focus < 0) seatLabel(sel, 60, 11);
  else {
    icon(COUNTER_ICONS[focus], 45, 7);
    seatLabel(sel, 69, 11);
  }
  int v = focus < 0 ? t.life[sel] : t.ctr[focus][sel];
  int y = 22 + (pickMode ? 0 : popLift(now - popAt, 3));
  if (focus < 0 && !pickMode) lifeJuice(y);
  const uint8_t *rm = focus == game::POISON ? REMAP_GREEN : nullptr;
  ui::number(v, y, pickMode ? REMAP_DESAT : flashRemap(rm), 55);
  if (!pickMode) ui::chevrons(v, y, 55);
  if (pickMode) ui::hint("TURN", "PICK", 60);
  else if (focus < 0 && batchSeat == sel && game::batchActive() && batchDelta) {
    char delta[12];
    snprintf(delta, sizeof delta, "%+d", batchDelta);
    textC(delta, multVisible() ? 44 : 60, 61, 1, batchDelta < 0 ? REMAP_RED : REMAP_GREEN);
  }
  if (multVisible()) {
    if (pickMode) {
      char label[6];
      snprintf(label, sizeof label, "X%d", game::settings.multStep);
      drawMultChip(60 - (textWidth(label) + 4) / 2, 76);
    } else drawMultChip(64, 61);
  }
  const int icons[] = {ICON_LIFE, ICON_CMD_DAMAGE, ICON_POISON, ICON_BACK, -1, ICON_MONARCH, ICON_MORE};
  for (int i = 0; i < 7; ++i) {
    const uint8_t *remap = i == 5 && t.monarch != sel ? REMAP_DESAT : nullptr;
    bool chosen = i == (pickMode ? pickCursor : focusedChip());
    ui::Point p = ui::handPos(i, chosen);
    if (i == 4) ui::multChip(p, game::settings.multStep, chosen, pickMode, ringMovedAt);
    else ui::chipIcon(p, 8, icons[i], chosen, remap, ringMovedAt,
                      game::settings.hints == game::HINTS_OFF ? now : lastInputAt, i, false, pickMode);
  }
  drawTip(TIP_PLAYER);
}

// MORE has six slots, with BACK at index three (six o'clock).
enum MItem { M_ENERGY, M_EXP, M_RAD, M_BACK, M_BLESSING, M_INITIATIVE, M_N };
static int moreSel = 0;
static void screenMore(const Input &in) {
  RingItem items[M_N] = {{ICON_ENERGY, nullptr}, {ICON_EXPERIENCE, nullptr}, {ICON_RAD, nullptr},
                        {ICON_BACK, nullptr}, {ICON_CITY_BLESSING, (t.blessing & (1 << sel)) ? nullptr : REMAP_DESAT},
                        {ICON_INITIATIVE, t.initiative == sel ? nullptr : REMAP_DESAT}};
  if (in.hold) { go(PLAYER); return; }
  int act = ringInput(in, M_N, moreSel);
  if (act >= 0) {
    if (act == M_BLESSING) {
      game::endBatch();
      game::beginChange();
      t.blessing ^= 1 << sel;
      game::endBatch();
      audio::sfx((t.blessing & (1 << sel)) ? audio::SFX_TOGGLE_ON : audio::SFX_TOGGLE_OFF);
    } else if (act == M_INITIATIVE) {
      toggleHolder(t.initiative);
    } else if (act != M_BACK) {
      focus = act == M_ENERGY ? game::ENERGY : act == M_EXP ? game::EXPERIENCE : game::RAD;
    }
    go(PLAYER);
    return;
  }
  bgSeat(sel);
  drawRing(items, M_N, moreSel, seatRamp(sel));
  static const char *names[] = {"ENERGY", "EXPERIENCE", "RAD", "BACK", "BLESSING", "INITIATIVE"};
  textC(names[moreSel], 60, 58);
}

// Commander damage is only staged here. HOLD leaves the table untouched.
static void commanderBg() { levels(SWIRL_LV[(millis() / 100) % 24], STEPS_DEFEAT, RAMP_R[1]); }
static void screenCmdrAmount(const Input &in) {
  audio::setMood(1);
  if (in.hold) { go(PLAYER); return; }
  if (in.turn) {
    cmdAmount = constrain(cmdAmount + in.turn * game::settings.multStep, 1, 99);
    audio::sfx(audio::SFX_MOVE);
  }
  if (in.press || (in.tap && ui::pillHit(in.tx, in.ty, 97, "NEXT"))) {
    go(CMDR_SOURCE);
    return;
  }
  commanderBg();
  icon(ICON_CMD_DAMAGE, 45, 10);
  seatLabel(sel, 69, 13);
  ui::number(cmdAmount, 32, REMAP_RED);
  ui::chevrons(cmdAmount, 32);
  if (multVisible()) drawMultChip(60 + numberWidth(cmdAmount, MD) / 2 + 2, 54);
  char before[8], after[8];
  snprintf(before, sizeof before, "%d", t.life[sel]);
  snprintf(after, sizeof after, "%d", max(-32768, (int)t.life[sel] - cmdAmount));
  ui::arrowLine(before, after, 74, seatRemap(sel), REMAP_RED);
  ui::pill("NEXT", 97, RAMP_G[2], RAMP_G[1]);
}
static void dealCommander() {
  game::endBatch();
  game::beginChange();  // snapshot both commander total and life before either changes
  shown[sel] = t.life[sel];
  t.cmd[sel][cmdSrc] = min(255, (int)t.cmd[sel][cmdSrc] + cmdAmount);
  t.life[sel] = max(-32768, (int)max(-32768, (int)t.life[sel] - cmdAmount));
  game::endBatch();
  lastCmdSrc[sel] = cmdSrc;
  batchSeat = sel;
  batchDelta = -cmdAmount;
  popAt = fxDamageAt = swordAt = millis();
  popDir = -1;
  swordSeat = cmdSrc;
  seatPopAt[cmdSrc] = millis();
  shake(min(8.0f, 1.5f + cmdAmount * 0.35f), cmdAmount >= 7 ? 550 : 220);
  audio::sfx(cmdAmount >= 7 ? audio::SFX_BIG_HIT : audio::SFX_STEP_DOWN, cmdAmount);
  go(OVERVIEW);
  checkEliminations();
}
static void screenCmdrSource(const Input &raw) {
  Input in = tipInput(TIP_SOURCE, raw) ? Input{} : raw;
  if (in.hold) { go(CMDR_AMOUNT); return; }
  if (in.turn) {
    int dir = sgn(in.turn), steps = abs(in.turn) % (t.players - 1);
    while (steps--) {
      do { cmdSrc = (cmdSrc + dir + t.players) % t.players; } while (cmdSrc == sel);
    }
    seatPopAt[cmdSrc] = millis();
    audio::sfx(audio::SFX_MOVE);
  }
  if (in.tap) {
    int hit = seatAt(in.tx, in.ty, t.players);
    if (hit >= 0 && hit != sel) { cmdSrc = hit; seatPopAt[hit] = millis(); audio::sfx(audio::SFX_MOVE); }
  }
  if (in.press || (in.tap && ui::pillHit(in.tx, in.ty, 77, "DEAL", 31))) {
    dealCommander();
    return;
  }
  commanderBg();
  drawSeats(cmdSrc, true, sel);
  seatLabel(cmdSrc, 60, 37, 2);
  char before[8], after[12];
  int old = t.cmd[sel][cmdSrc];
  snprintf(before, sizeof before, "%d", old);
  snprintf(after, sizeof after, "%d/21", min(255, old + cmdAmount));
  ui::arrowLine(before, after, 58, nullptr, REMAP_RED);
  ui::pill("DEAL", 77, RAMP_R[2], RAMP_R[1], 31);
  drawTip(TIP_SOURCE);
}

// Table menu ------------------------------------------------------------------

enum TItem { T_DICE, T_COIN, T_STARTER, T_DAYNIGHT, T_BACK, T_UNDO, T_SETTINGS, T_NEW, T_N };
static int tSel = 0;
static void startFlip();
static int dieIdx = 5, dieCount = 1;
static void startRoll();

static void screenTMenu(const Input &in) {
  audio::setMood(2);
  RingItem items[T_N] = {
      {ICON_D20, nullptr},
      {ICON_COIN, nullptr},
      {ICON_EXPERIENCE, REMAP_STAR_GOLD},
      {t.dayNight == game::DN_NIGHT ? ICON_NIGHT : ICON_DAY, t.dayNight ? nullptr : REMAP_DESAT},
      {ICON_BACK, nullptr},
      {ICON_REWIND, nullptr},
      {ICON_SETTINGS, nullptr},
      {ICON_TIMER, nullptr},
  };
  if (in.hold || idleFor(12000)) {
    go(OVERVIEW);
    return;
  }
  if (in.turn || in.tap || in.press) lastInputAt = millis();
  int act = ringInput(in, T_N, tSel);
  if (act >= 0) {
    switch (act) {
      case T_BACK: audio::sfx(audio::SFX_BACK); go(OVERVIEW); return;
      case T_DICE: audio::sfx(audio::SFX_SELECT); startRoll(); return;
      case T_COIN: audio::sfx(audio::SFX_SELECT); startFlip(); return;
      case T_STARTER: audio::sfx(audio::SFX_SELECT); startRoulette(); return;
      case T_DAYNIGHT:
        game::beginChange();
        t.dayNight = t.dayNight == game::DN_DAY ? game::DN_NIGHT : game::DN_DAY;
        game::endBatch();
        audio::sfx(audio::SFX_TOGGLE_ON);
        break;
      case T_UNDO:
        if (game::undo()) {
          resyncAfterUndo();
          audio::sfx(audio::SFX_UNDO);
          shake(2, 200);
        } else {
          audio::sfx(audio::SFX_TOGGLE_OFF);
        }
        go(OVERVIEW);
        return;
      case T_SETTINGS: audio::sfx(audio::SFX_SELECT); go(SETTINGS); return;
      case T_NEW:
        audio::sfx(audio::SFX_SELECT);
        setupPlayers = t.players;
        go(SETUP_PLAYERS);
        return;
    }
  }

  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, 29);
  drawRing(items, T_N, tSel, RAMP_B);
  static const char *names[T_N] = {"DICE", "COIN", "WHO STARTS", "DAY/NIGHT", "BACK", "UNDO",
                                   "SETTINGS", "NEW GAME"};
  char sub[12] = "";
  switch (tSel) {
    case T_DAYNIGHT:
      snprintf(sub, sizeof sub, "%s", t.dayNight == game::DN_OFF ? "OFF" : (t.dayNight == game::DN_DAY ? "DAY" : "NIGHT"));
      break;
    case T_UNDO: {
      const game::Table *old = game::peekUndo();
      snprintf(sub, sizeof sub, "NOTHING");
      if (!old) break;
      bool found = false;
      for (int p = 0; p < t.players && !found; ++p) {
        int d = t.life[p] - old->life[p];
        if (d) { snprintf(sub, sizeof sub, "P%d %+d", p + 1, d); found = true; }
      }
      static const char *counterNames[] = {"PSN", "EN", "EXP", "RAD"};
      for (int p = 0; p < t.players && !found; ++p)
        for (int c = 0; c < game::NCOUNTERS && !found; ++c) {
          int d = t.ctr[c][p] - old->ctr[c][p];
          if (d) { snprintf(sub, sizeof sub, "P%d %s%+d", p + 1, counterNames[c], d); found = true; }
        }
      if (!found && t.monarch != old->monarch) {
        if (old->monarch < 0) snprintf(sub, sizeof sub, "CROWN OFF");
        else snprintf(sub, sizeof sub, "CROWN P%d", old->monarch + 1);
      } else if (!found && t.initiative != old->initiative) {
        if (old->initiative < 0) snprintf(sub, sizeof sub, "INIT OFF");
        else snprintf(sub, sizeof sub, "INIT P%d", old->initiative + 1);
      } else if (!found && t.blessing != old->blessing) {
        for (int p = 0; p < t.players; ++p)
          if ((t.blessing ^ old->blessing) & (1 << p)) { snprintf(sub, sizeof sub, "P%d BLESS", p + 1); break; }
      } else if (!found && t.dayNight != old->dayNight) {
        snprintf(sub, sizeof sub, "TO %s", old->dayNight == game::DN_OFF ? "OFF" : old->dayNight == game::DN_DAY ? "DAY" : "NIGHT");
      }
      break;
    }
    default: break;
  }
  textC(names[tSel], 60, 58);
  if (sub[0]) textC(sub, 60, 70, 1, tSel == T_UNDO ? REMAP_RED : REMAP_GOLD);
}

// Settings ----------------------------------------------------------------------

enum SItem { S_MUSIC, S_VOLUME, S_OUTPUT, S_BRIGHT, S_CRT, S_BACK, S_KNOB, S_CONTROLS, S_RESET, S_HINTS, S_N };
static int sSel = 0;
static uint32_t resetArmedAt = 0;
static const uint8_t BRIGHTNESS[4] = {50, 100, 160, 230};

static void applySettings() {
  auto &st = game::settings;
  setScanlines(st.scanlines);
  M5Dial.Display.setBrightness(BRIGHTNESS[st.brightness & 3]);
  audio::setOutput((audio::Output)st.output);
  audio::setVolume(st.volume);
  audio::setMusicEnabled(st.music);
}
static void screenSettings(const Input &in) {
  audio::setMood(2);
  auto &st = game::settings;
  RingItem items[S_N] = {
      {ICON_MUSIC, st.music ? nullptr : REMAP_DESAT}, {ICON_SOUND, st.volume ? nullptr : REMAP_DESAT},
      {ICON_MUSIC, REMAP_GOLD}, {ICON_DAY, nullptr},
      {ICON_SETTINGS, st.scanlines ? nullptr : REMAP_DESAT}, {ICON_BACK, nullptr}, {ICON_REWIND, nullptr},
      {ICON_PLAYER, nullptr}, {ICON_DEFEATED, nullptr}, {ICON_MORE, nullptr},
  };
  if (in.hold || idleFor(20000)) { go(TMENU); return; }
  int act = ringInput(in, S_N, sSel);
  if (act >= 0) {
    bool on = true;
    if (act != S_RESET) resetArmedAt = 0;
    switch (act) {
      case S_BACK: audio::sfx(audio::SFX_BACK); go(TMENU); return;
      case S_MUSIC: on = st.music = !st.music; break;
      case S_VOLUME: st.volume = (st.volume + 1) % 4; on = st.volume; break;
      case S_OUTPUT:
        st.output = st.output == audio::OUT_BUZZER ? audio::OUT_SOFT
                    : st.output == audio::OUT_SOFT ? audio::OUT_SYNTH : audio::OUT_BUZZER;
        break;
      case S_BRIGHT: st.brightness = (st.brightness + 1) % 4; break;
      case S_CRT: on = st.scanlines = !st.scanlines; break;
      case S_KNOB: st.knobReverse = !st.knobReverse; break;
      case S_CONTROLS: controlsBack = SETTINGS; go(CONTROLS); return;
      case S_HINTS: st.hints = (st.hints + 1) % 3; break;
      case S_RESET:
        if (resetArmedAt && millis() - resetArmedAt < 3000) {
          game::resetSettings();
          resetArmedAt = 0;
          shake(3, 250);
        } else {
          resetArmedAt = millis();
          audio::sfx(audio::SFX_MOVE);
          return;
        }
        break;
    }
    game::saveSettings();
    applySettings();
    audio::sfx(on ? audio::SFX_TOGGLE_ON : audio::SFX_TOGGLE_OFF);
    ringMovedAt = millis();
  }
  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, 29);
  drawRing(items, S_N, sSel, RAMP_B);
  static const char *names[S_N] = {"MUSIC", "VOLUME", "SPEAKER", "BRIGHTNESS", "CRT LINES", "BACK",
                                  "KNOB DIR", "CONTROLS", "RESET", "HINTS"};
  char sub[16] = "";
  switch (sSel) {
    case S_MUSIC: snprintf(sub, sizeof sub, "%s", st.music ? "ON" : "OFF"); break;
    case S_VOLUME: snprintf(sub, sizeof sub, st.volume ? "%d/3" : "MUTE", st.volume); break;
    case S_OUTPUT:
      snprintf(sub, sizeof sub, "%s", st.output == audio::OUT_SYNTH ? "SYNTH" : st.output == audio::OUT_SOFT ? "SOFT" : "CLASSIC");
      break;
    case S_BRIGHT: snprintf(sub, sizeof sub, "%d/4", st.brightness + 1); break;
    case S_CRT: snprintf(sub, sizeof sub, "%s", st.scanlines ? "ON" : "OFF"); break;
    case S_KNOB: snprintf(sub, sizeof sub, "%s", st.knobReverse ? "REVERSED" : "NORMAL"); break;
    case S_CONTROLS: snprintf(sub, sizeof sub, "HELP"); break;
    case S_HINTS: snprintf(sub, sizeof sub, "%s", st.hints == game::HINTS_AUTO ? "AUTO" : st.hints == game::HINTS_ON ? "ON" : "OFF"); break;
    case S_RESET: snprintf(sub, sizeof sub, "%s", resetArmedAt && millis() - resetArmedAt < 3000 ? "AGAIN?" : "DEFAULTS"); break;
    default: break;
  }
  textC(names[sSel], 60, 58);
  if (sub[0]) textC(sub, 60, 70, 1, REMAP_GOLD);
}
static void screenControls(const Input &in) {
  if (in.press || in.hold || (in.tap && ui::pillHit(in.tx, in.ty, 97, "GOT IT"))) {
    game::settings.seenControls = true;
    game::saveSettings();
    audio::sfx(audio::SFX_SELECT);
    go(controlsBack);
    return;
  }
  static const uint8_t neutral[] = {OUTLINE, DARK, DARK, MID, GRAY, LIGHT};
  levels(SWIRL_LV[(millis() / 100) % 24], neutral, GRAY);
  textC("CONTROLS", 60, 11, 1, REMAP_GOLD);
  ui::hint("TURN", "CHANGE", 24);
  ui::hint("PRESS", "OK", 37);
  ui::hint("HOLD", "MORE", 50);
  ui::hint("TAP", "BUTTONS", 63);
  ui::pill("GOT IT", 97, 35, 34);
}

// Dice --------------------------------------------------------------------------

static const int DIE_SIDES[] = {4, 6, 8, 10, 12, 20, 100};
static const int DIE_ICONS[] = {ICON_D4, ICON_D6, ICON_D8, ICON_D10, ICON_D12, ICON_D20, ICON_D10};
static const int NDICE = 7;
static int diceRes[6], diceShownTotal = 0;
static uint32_t diceTickAt = 0;
static bool diceLanded = true;

static void startRoll() {
  for (int i = 0; i < dieCount; ++i) diceRes[i] = 1 + esp_random() % DIE_SIDES[dieIdx];
  diceLanded = false;
  diceTickAt = 0;
  go(DICE);
}

static void screenDice(const Input &in) {
  audio::setMood(2);
  uint32_t now = millis();
  bool rolling = now - screenAt < 650;
  if (in.hold) {
    go(TMENU);
    return;
  }
  if (!rolling) {
    if (in.turn) {
      dieCount = constrain(dieCount + in.turn, 1, 6);
      popAt = now;
      popDir = 1;
      audio::sfx(audio::SFX_MOVE);
    }
    if (in.tap) {
      int hit = ringHit(in, NDICE);
      if (hit >= 0) {
        dieIdx = hit;
        ringMovedAt = now;
        audio::sfx(audio::SFX_MOVE);
      } else if (inCenter(in)) {
        startRoll();
        return;
      }
    }
    if (in.press) {
      startRoll();
      return;
    }
  }
  int total = 0, maxed = 0, ones = 0;
  for (int i = 0; i < dieCount; ++i) {
    total += diceRes[i];
    maxed += diceRes[i] == DIE_SIDES[dieIdx];
    ones += diceRes[i] == 1;
  }
  bool crit = maxed == dieCount, fumble = ones == dieCount;
  if (rolling) {
    if (now - diceTickAt > 55) {
      diceTickAt = now;
      diceShownTotal = dieCount + esp_random() % (dieCount * DIE_SIDES[dieIdx] - dieCount + 1);
      audio::sfx(audio::SFX_DICE_TICK);
    }
  } else if (!diceLanded) {
    diceLanded = true;
    diceShownTotal = total;
    popAt = now;
    popDir = fumble ? -1 : 1;
    if (crit) {
      fxHealAt = now;
      healRemap = REMAP_SPARK_GOLD;
      shake(4, 350);
      audio::sfx(audio::SFX_CRIT_HIGH);
    } else if (fumble) {
      fxDamageAt = now;
      shake(5, 350);
      audio::sfx(audio::SFX_CRIT_LOW);
    } else {
      audio::sfx(audio::SFX_DICE_LAND);
    }
  }

  levels(SWIRL_LV[(now / 100) % 24], STEPS_TITLE, 29);
  RingItem items[NDICE];
  for (int i = 0; i < NDICE; ++i) items[i] = {DIE_ICONS[i], nullptr};
  // ring (without the big centre icon drawRing adds)
  for (int i = 0; i < NDICE; ++i) {
    int x, y;
    ringPos(i, NDICE, x, y);
    if (i == dieIdx) {
      int lift = popLift(now - ringMovedAt, 3) - 1;
      fillCircle(x, y + lift, 11, OUTLINE);
      fillCircle(x, y + lift, 10, RAMP_B[3]);
      icon(items[i].icon, x - 8, y - 8 + lift);
    } else {
      icon(items[i].icon, x - 8, y - 8 + bob(i));
    }
  }
  if (diceLanded) drawFx(60, 58);
  char label[10];
  snprintf(label, sizeof label, "%dD%d", dieCount, DIE_SIDES[dieIdx]);
  textC(label, 60, 28, 1, REMAP_GOLD);
  int jx = rolling ? (int)(esp_random() % 5) - 2 : 0;
  const uint8_t *rm = nullptr;
  if (diceLanded && crit) rm = REMAP_GOLD;
  if (diceLanded && fumble) rm = REMAP_RED;
  number(diceShownTotal, 60 + jx, 40 + popLift(now - popAt, 4), MD, rm);
  if (diceLanded && dieCount > 1 && dieCount <= 4) {
    char each[24] = "";
    int len = 0;
    for (int i = 0; i < dieCount; ++i) len += snprintf(each + len, sizeof each - len, i ? " %d" : "%d", diceRes[i]);
    textC(each, 60, 80);
  }
}

// Coin --------------------------------------------------------------------------

static bool coinHeads = true;
static bool coinLanded = false;
static int coinLastFrame = -1;

static void startFlip() {
  coinHeads = esp_random() & 1;
  coinLanded = false;
  coinLastFrame = -1;
  go(COIN);
}

static void screenCoin(const Input &in) {
  audio::setMood(2);
  uint32_t t0 = millis() - screenAt;
  const uint32_t spinMs = 24 * 45;  // two full turns
  bool spinning = t0 < spinMs;
  if (in.hold) {
    go(TMENU);
    return;
  }
  if (!spinning && (in.turn || in.tap || in.press)) {
    startFlip();
    return;
  }
  int frame;
  if (spinning) {
    frame = (t0 / 45) % 12;
    if (frame != coinLastFrame && frame % 6 == 0) audio::sfx(audio::SFX_COIN_TICK);
    coinLastFrame = frame;
  } else {
    frame = coinHeads ? 12 : 13;
    if (!coinLanded) {
      coinLanded = true;
      popAt = millis();
      popDir = 1;
      shake(2.5f, 200);
      audio::sfx(audio::SFX_COIN_LAND);
    }
  }
  levels(SWIRL_LV[(millis() / 100) % 24], STEPS_TITLE, 29);
  int bounce = spinning ? -(int)(18 * sinf(M_PI * t0 / (float)spinMs)) : popLift(millis() - popAt, 4);
  blit(FX_COIN[frame], FX_COIN_W, FX_COIN_H, 60 - 32, 18 + bounce, 4);
  if (!spinning) textC(coinHeads ? "HEADS" : "TAILS", 60, 88, 2, coinHeads ? REMAP_GOLD : nullptr);
}

// Splashes ------------------------------------------------------------------------

static void afterSplash() {
  if (game::alive() == 1 && t.players > 1 && !victoryShown) {
    victoryShown = true;
    audio::sfx(audio::SFX_VICTORY);
    shake(5, 500);
    go(VICTORY);
    return;
  }
  // a second player may have died in the same batch
  checkEliminations();
  if (screen != ELIM) go(OVERVIEW);
}

static void screenElim(const Input &in) {
  audio::setMood(1);
  uint32_t since = millis() - screenAt;
  if (since > 500 && (in.press || in.tap || in.hold || since > 5000)) {
    screen = OVERVIEW;  // lets checkEliminations queue the next one
    afterSplash();
    return;
  }
  levels(SWIRL_LV[(millis() / 120) % 24], STEPS_DEFEAT, -1);
  blit(ART_DEFEAT, N, N, 0, popLift(since, 6));
  seatLabel(elimSeat, 60, 99, 1);
}

static void screenVictory(const Input &in) {
  audio::setMood(0);
  if (millis() - screenAt > 600 && (in.press || in.tap || in.hold)) {
    go(OVERVIEW);
    return;
  }
  levels(RAYS_LV[(millis() / 80) % 12], STEPS_VICTORY, -1);
  blit(ART_VICTORY, N, N, 0, popLift(millis() - screenAt, 6));
  int winner = 0;
  for (int p = 0; p < t.players; ++p)
    if (!game::dead(p)) winner = p;
  char buf[20];
  snprintf(buf, sizeof buf, "P%d WINS", winner + 1);
  textC(buf, 60, 99, 1, seatRemap(winner));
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
  M5Dial.begin(cfg, false /*encoder*/, false /*RFID*/);
  encoder::begin(40, 41);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never block the render loop on an unread USB port
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lgfx::i2c::init(TOUCH_I2C_PORT, 11, 12);

  gfx::init();
  ui::init();
  initRemaps();
  game::load();
  for (int p = 0; p < game::MAXP; ++p) shown[p] = t.life[p];
  for (int p = 0; p < t.players; ++p)
    if (game::dead(p)) elimMask |= 1 << p;
  victoryShown = game::alive() <= 1;
  sel = 0;
  memset(lastCmdSrc, -1, sizeof lastCmdSrc);

  audio::begin(BUZZER_PIN);
  applySettings();
  go(game::settings.seenControls ? TITLE : CONTROLS);
  Serial.println("lifedial: ready");
}

static uint32_t fpsFrames = 0, fpsAt = 0;
static float fps = 0;

static void drawScreen(const Input &in) {
  switch (screen) {
    case TITLE: screenTitle(in); break;
    case SETUP_PLAYERS: screenSetupPlayers(in); break;
    case SETUP_LIFE: screenSetupLife(in); break;
    case STARTER: screenStarter(in); break;
    case OVERVIEW: screenOverview(in); break;
    case PLAYER: screenPlayer(in); break;
    case MORE: screenMore(in); break;
    case TMENU: screenTMenu(in); break;
    case SETTINGS: screenSettings(in); break;
    case CONTROLS: screenControls(in); break;
    case CMDR_AMOUNT: screenCmdrAmount(in); break;
    case CMDR_SOURCE: screenCmdrSource(in); break;
    case DICE: screenDice(in); break;
    case COIN: screenCoin(in); break;
    case ELIM: screenElim(in); break;
    case VICTORY: screenVictory(in); break;
  }
}

void loop() {
  Input in = pollInput();
  uint32_t now = millis();
  if (in.tap) ui::touch(in.tx, in.ty, now);
  if (in.turn || in.tap || in.press || in.hold) lastInputAt = now;
  audio::update();
  Screen before = screen;
  drawScreen(in);
  // Render transitions in this frame; tutorial dismissal never forwards its input.
  for (int i = 0; i < 3 && screen != before; ++i) {
    before = screen;
    drawScreen(Input{});
  }
  ui::ripple(now);
  present();
  game::update();

  if (++fpsFrames == 60) {
    fps = 60000.0f / (now - fpsAt);
    fpsAt = now;
    fpsFrames = 0;
  }
  if (in.dump) dumpFramebuffer();
  if (in.state)
    Serial.printf("state screen=%s players=%d sel=%d cursor=%d focus=%s cmdr_amount=%d cmdr_source=%d "
                  "turn=%d round=%d life=%d,%d,%d,%d,%d,%d,%d,%d poison=%d monarch=%d alive=%d fps=%.1f "
                  "hints=%d tipsSeen=%d tipDismissed=%d pick=%d pick_cursor=%d mult=%d\n",
                  SCREEN_NAMES[screen], t.players, sel, sel,
                  focus < 0 ? "life" : focus == game::POISON ? "poison" : focus == game::ENERGY ? "energy" :
                  focus == game::EXPERIENCE ? "experience" : "rad", cmdAmount, cmdSrc,
                  t.turn, t.round, t.life[0], t.life[1], t.life[2], t.life[3], t.life[4], t.life[5],
                  t.life[6], t.life[7], t.ctr[game::POISON][sel], t.monarch, game::alive(), fps,
                  game::settings.hints, game::settings.tipsSeen, tipDismissed, pickMode, pickCursor, game::settings.multStep);
}
