// Life Dial: a Balatro-flavoured MTG life counter for 2-8 players on one
// M5Stack Dial. See ../DESIGN.md for the UX; gfx.* renders, game.* holds the
// table, audio.* plays music and effects.
//
// Arena controls: knob = selected player's life, tap seat = select,
// tap centre = player menu, press = pass turn, hold = table menu,
// press + turn = mult (x5 / x10 per click).
// Serial test harness (115200): "+n" "-n" turn, "*n" mult turn, "b" press, "B" hold,
// "t x y" tap (device px), "d" dump framebuffer, "s" print state.
#include <M5Dial.h>

#include "assets_gen.h"
#include "audio.h"
#include "game.h"
#include "gfx.h"

using namespace gfx;
using game::t;

static const int BUZZER_PIN = 3;
static const int BUTTON_PIN = 42;  // knob press, active low
static const int TOUCH_I2C_PORT = 1;
static const int TOUCH_ADDR = 0x38;
static const uint32_t TOUCH_FREQ = 400000;
static const int ENC_PER_STEP = 4;  // quadrature counts per detent
static const int ENC_DIR = 1;       // clockwise = up
static const int ROT_SENSE = 1;     // flip if auto-rotate faces the wrong player

// ---------------------------------------------------------------------------
// Input: hardware and the serial harness feed one event struct

struct Input {
  int turn = 0;
  bool mult = false;  // turned while the knob was held down: steps are xN
  bool press = false, hold = false, tap = false;
  int tx = 0, ty = 0;  // native (120px) coords
  bool dump = false, state = false;
};

static long lastEnc = 0;
static bool btnDown = false, holdFired = false, btnTurned = false;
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
      case '*':
        in.turn += atoi(serBuf + 1) * game::settings.multStep;
        in.mult = true;
        break;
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
    btnTurned = false;
  }

  // Turning while the knob is pressed is Balatro "mult": every click counts
  // x5 (or x10). Pressing then turning cancels the press/hold.
  long enc = M5Dial.Encoder.read();
  long steps = (enc - lastEnc) / ENC_PER_STEP;
  if (steps) {
    lastEnc += steps * ENC_PER_STEP;
    int s = steps * ENC_DIR * (game::settings.knobReverse ? -1 : 1);
    if (b && !holdFired) {
      btnTurned = true;
      in.mult = true;
      s *= game::settings.multStep;
    }
    in.turn += s;
  }

  if (b && !holdFired && !btnTurned && now - btnAt > 700) {
    in.hold = true;
    holdFired = true;
  }
  if (!b && btnDown && !holdFired && !btnTurned && now - btnAt > 20) in.press = true;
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

enum Screen { TITLE, SETUP_PLAYERS, SETUP_LIFE, STARTER, ARENA, PMENU, TMENU, SETTINGS, COUNTER, CMDR, DICE,
              COIN, ELIM, VICTORY };
static const char *SCREEN_NAMES[] = {"title", "players", "life", "starter", "arena", "pmenu", "tmenu",
                                     "settings", "counter", "cmdr", "dice", "coin", "elim", "victory"};

static Screen screen = TITLE;
static uint32_t screenAt = 0;
static uint32_t lastInputAt = 0;
static int sel = 0;              // selected seat
static int shown[game::MAXP];    // rolling life display
static uint32_t rollAt = 0;
static int rot = 0;

static uint32_t popAt = 0, fxDamageAt = 0, fxHealAt = 0, seatPopAt[game::MAXP];
static int popDir = 0;
static int batchSeat = -1, batchDelta = 0, streak = 0, streakDir = 0;
static bool bigHit = false;
static const uint8_t *healRemap = nullptr;  // sparkle tint (green, or gold for crits)

static uint8_t elimMask = 0;
static int elimSeat = -1;
static bool victoryShown = false;

static void go(Screen s) {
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

// Seat geometry: seat i sits at its physical angle on the ring; when the
// screen is rotated to face someone, the ring counter-rotates to stay put.
static float seatAngle(int i, int n) { return -M_PI / 2 + i * 2 * M_PI / n - ROT_SENSE * rot * M_PI / 2; }
static void seatPos(int i, int n, int r, int &x, int &y) {
  float a = seatAngle(i, n);
  x = 60 + (int)lroundf(cosf(a) * r);
  y = 60 + (int)lroundf(sinf(a) * r);
}
static int faceRotation(int seat) {
  float a = -M_PI / 2 + seat * 2 * M_PI / t.players;
  int r = (int)lroundf(ROT_SENSE * (a - M_PI / 2) / (M_PI / 2));
  return ((r % 4) + 4) % 4;
}
static int seatAt(int tx, int ty, int n, int maxDist = 15) {
  int best = -1, bestD = maxDist * maxDist;
  for (int i = 0; i < n; ++i) {
    int x, y;
    seatPos(i, n, 46, x, y);
    int d = (x - tx) * (x - tx) + (y - ty) * (y - ty);
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}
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

// Balatro's red "mult" chip, shown while the knob is held and turned.
static uint32_t multAt = 0;
static bool multVisible() {
  uint32_t now = millis();
  return (btnDown && (btnTurned || now - btnAt > 150) && !holdFired) || (multAt && now - multAt < 700);
}
static void drawMultChip(int x, int y) {
  char buf[6];
  snprintf(buf, sizeof buf, "X%d", game::settings.multStep);
  int w = textWidth(buf) + 4, h = 12;
  int lift = popLift(millis() - multAt, 3);
  for (int j = -1; j <= h; ++j)
    for (int i = -1; i <= w; ++i) {
      bool corner = (i <= 0 || i >= w - 1) && (j <= 0 || j >= h - 1);
      if (!corner) px(x + i, y + j + lift, (i < 0 || j < 0 || i >= w || j >= h) ? OUTLINE : (j >= h - 3 ? 10 : 11));
    }
  text(buf, x + 2, y + 1 + lift);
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

static void passTurn() {
  game::beginChange();
  int from = t.turn;
  int nt = game::nextAlive(from);
  for (int i = 1; i <= t.players; ++i) {
    int p = (from + i) % t.players;
    if (p == t.starter) t.round++;
    if (p == nt) break;
  }
  t.turn = nt;
  sel = nt;
  seatPopAt[nt] = millis();
  batchSeat = -1;
  game::endBatch();  // the next life change starts its own undo step
  audio::sfx(audio::SFX_PASS_TURN);
}

// ---------------------------------------------------------------------------
// Seat ring

static int seatRadius() { return t.players <= 6 ? 11 : 10; }

// What a seat disc shows: life (default) or another per-seat value.
static void drawSeat(int p, int n, int value, bool selected, bool turnMark, bool dimmed) {
  uint32_t now = millis();
  int r = seatRadius();
  int lift = popLift(now - seatPopAt[p], 3) + bob(p);
  int dist = 46 - (selected ? 3 : 0) + lift;
  int x, y;
  seatPos(p, n, dist, x, y);
  const uint8_t *ramp = seatRamp(p);
  bool isDead = game::dead(p);
  if (turnMark) {
    fillCircle(x, y, r + 3, OUTLINE);
    fillCircle(x, y, r + 2, 27);
  }
  fillCircle(x, y, r + 1, selected ? CREAM : OUTLINE);
  if (selected) fillCircle(x, y, r, OUTLINE);
  uint8_t base = isDead || dimmed ? (uint8_t)MID : ramp[1], hi = isDead || dimmed ? (uint8_t)GRAY : ramp[2];
  fillCircle(x, y, r - (selected ? 1 : 0), base);
  fillCircle(x - 1, y - 1, r - 3, hi);
  if (isDead) {
    icon(ICON_DEFEATED, x - 8, y - 8);
  } else {
    char buf[6];
    snprintf(buf, sizeof buf, "%d", value);
    text(buf, x - textWidth(buf) / 2, y - 4, 1, dimmed ? REMAP_GRAY : nullptr);
  }
  // little crown / torch pips inside the disc
  if (t.monarch == p) {
    static const char *crown[] = {"Y.Y.Y", "YYYYY"};
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 5; ++i)
        if (crown[j][i] == 'Y') px(x - 2 + i, y - r + 1 + j, 27);
  }
  if (t.initiative == p) {
    px(x, y + r - 3, 35);
    px(x - 1, y + r - 2, 34);
    px(x, y + r - 2, 35);
    px(x + 1, y + r - 2, 34);
  }
}

static void drawSeats(bool showTurn, int highlight, const int *values = nullptr, int dimSeat = -1) {
  for (int p = 0; p < t.players; ++p)
    if (p != highlight)
      drawSeat(p, t.players, values ? values[p] : shown[p], false, showTurn && p == t.turn, p == dimSeat);
  if (highlight >= 0 && highlight < t.players)
    drawSeat(highlight, t.players, values ? values[highlight] : shown[highlight], true,
             showTurn && highlight == t.turn, highlight == dimSeat);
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
  float a = -M_PI / 2 + i * 2 * M_PI / n;
  x = 60 + (int)lroundf(cosf(a) * 44);
  y = 60 + (int)lroundf(sinf(a) * 44);
}

static int ringHit(const Input &in, int n) {
  int best = -1, bestD = 14 * 14;
  for (int i = 0; i < n; ++i) {
    int x, y;
    ringPos(i, n, x, y);
    int d = (x - in.tx) * (x - in.tx) + (y - in.ty) * (y - in.ty);
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}

static uint32_t ringMovedAt = 0;

static void drawRing(const RingItem *items, int n, int cur, const uint8_t *hiRamp) {
  uint32_t now = millis();
  for (int i = 0; i < n; ++i) {
    int x, y;
    ringPos(i, n, x, y);
    if (i == cur) {
      int lift = popLift(now - ringMovedAt, 3) - 1 + bob(i);
      fillCircle(x, y + lift, 11, OUTLINE);
      fillCircle(x, y + lift, 10, hiRamp[3]);
      fillCircle(x - 1, y + lift - 1, 7, hiRamp[4]);
      icon(items[i].icon, x - 8, y - 8 + lift, 1, items[i].remap);
    } else {
      icon(items[i].icon, x - 8, y - 8 + bob(i), 1, items[i].remap);
    }
  }
  icon(items[cur].icon, 60 - 16, 30 + popLift(now - ringMovedAt, 4), 2, items[cur].remap);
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
    if (inCenter(in)) return cur;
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
    if (t.started) go(ARENA);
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
  uint8_t keep = t.players;
  t.players = setupPlayers;  // preview the ring at the chosen size
  for (int p = 0; p < setupPlayers; ++p) {
    int x, y;
    seatPos(p, setupPlayers, 46 + popLift(millis() - seatPopAt[p], 4) + bob(p), x, y);
    fillCircle(x, y, 10, OUTLINE);
    fillCircle(x, y, 9, seatRamp(p)[2]);
    fillCircle(x - 1, y - 1, 6, seatRamp(p)[3]);
    char buf[3];
    snprintf(buf, sizeof buf, "%d", p + 1);
    textC(buf, x, y - 4);
  }
  t.players = keep;
  number(setupPlayers, 60, 36 + popLift(millis() - popAt, 4), BIG);
  textC("PLAYERS", 60, 86);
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
      t.starter = t.turn = rWinner;
      t.started = true;
      t.round = 1;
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
    go(ARENA);
    return;
  }
  bgSeat(rCur);
  drawSeats(false, rCur);
  if (!rDone) {
    textC("WHO", 60, 48);
    textC("STARTS?", 60, 60);
  } else {
    drawFx(60, 56);
    seatLabel(rWinner, 60, 36 + popLift(now - popAt, 5), 3);
    textC("GOES FIRST", 60, 70, 1, REMAP_GOLD);
  }
}

// Arena -----------------------------------------------------------------------

static void screenArena(const Input &in) {
  uint32_t now = millis();
  bool danger = false;
  for (int p = 0; p < t.players; ++p) danger |= !game::dead(p) && t.life[p] <= 5;
  audio::setMood(danger ? 1 : 0);

  if (in.turn) changeLife(sel, in.turn);
  if (screen != ARENA) return;
  if (in.tap) {
    int s = seatAt(in.tx, in.ty, t.players);
    if (s >= 0) {
      if (s != sel) {
        sel = s;
        batchSeat = -1;
        seatPopAt[s] = now;
        audio::sfx(audio::SFX_MOVE);
      }
    } else if (inCenter(in)) {
      audio::sfx(audio::SFX_SELECT);
      go(PMENU);
      return;
    }
  }
  if (in.press) passTurn();
  if (in.hold) {
    audio::sfx(audio::SFX_SELECT);
    go(TMENU);
    return;
  }

  // rolling numbers: big swings (undo, commander damage) count instead of jump
  if (now - rollAt > 30) {
    rollAt = now;
    for (int p = 0; p < t.players; ++p)
      if (shown[p] != t.life[p]) shown[p] += sgn(t.life[p] - shown[p]);
  }

  bgSeat(sel);
  bool onFire = game::batchActive() && batchSeat == sel && abs(batchDelta) >= 7;
  int numY = 44 + popLift(now - popAt, 4) + bob(0);
  if (onFire) blit(FX_FIRE[(now / 70) % FX_FIRE_N], FX_FIRE_W, FX_FIRE_H, 20, numY + 37 - FX_FIRE_H + 2);
  drawFx(60, 62);
  const uint8_t *normal = t.life[sel] <= 5 ? REMAP_RED : nullptr;
  if (game::dead(sel)) normal = REMAP_GRAY;
  number(shown[sel], 60, numY, MD, batchSeat == sel ? flashRemap(normal) : normal);
  if (multVisible()) drawMultChip(60 + numberWidth(shown[sel], MD) / 2 - 12, numY - 7);

  // label: "P3" in seat color, then the running batch delta
  char who[12], delta[12] = "";
  snprintf(who, sizeof who, "P%d", sel + 1);
  if (game::batchActive() && batchSeat == sel && batchDelta) snprintf(delta, sizeof delta, " %+d", batchDelta);
  int w = textWidth(who) + (delta[0] ? textWidth(delta) - 1 : 0);
  int x = 60 - w / 2;
  text(who, x, 31, 1, seatRemap(sel));
  if (delta[0]) text(delta, x + textWidth(who) - 1, 31, 1, batchDelta < 0 ? REMAP_RED : REMAP_GREEN);

  // status row: day/night, poison, worst commander damage
  int maxCmd = 0;
  for (int s = 0; s < game::MAXP; ++s) maxCmd = max(maxCmd, (int)t.cmd[sel][s]);
  int poison = t.ctr[game::POISON][sel];
  char pb[4], cb[4];
  snprintf(pb, sizeof pb, "%d", poison);
  snprintf(cb, sizeof cb, "%d", maxCmd);
  int items = (t.dayNight != game::DN_OFF) + (poison > 0) + (maxCmd > 0);
  int total = (t.dayNight != game::DN_OFF ? 16 : 0) + (poison ? 16 + textWidth(pb) : 0) +
              (maxCmd ? 16 + textWidth(cb) : 0) + (items > 1 ? (items - 1) * 3 : 0);
  x = 60 - total / 2;
  int y = 80;
  if (t.dayNight != game::DN_OFF) {
    icon(t.dayNight == game::DN_DAY ? ICON_DAY : ICON_NIGHT, x, y);
    x += 19;
  }
  if (poison) {
    icon(ICON_POISON, x, y);
    text(pb, x + 15, y + 3, 1, REMAP_GREEN);
    x += 16 + textWidth(pb) + 3;
  }
  if (maxCmd) {
    icon(ICON_CMD_DAMAGE, x, y);
    text(cb, x + 15, y + 3);
  }

  drawSeats(true, sel);
}

// Player menu -----------------------------------------------------------------

enum PItem { P_BACK, P_POISON, P_CMDR, P_ENERGY, P_EXP, P_RAD, P_MONARCH, P_INITIATIVE, P_BLESSING, P_N };
static int pSel = 0;
static game::Counter counterKind = game::POISON;
static int cmdSrc = -1;

static void screenPMenu(const Input &in) {
  audio::setMood(2);
  RingItem items[P_N] = {
      {ICON_LIFE, nullptr},       {ICON_POISON, nullptr},
      {ICON_CMD_DAMAGE, nullptr}, {ICON_ENERGY, nullptr},
      {ICON_EXPERIENCE, nullptr}, {ICON_RAD, nullptr},
      {ICON_MONARCH, t.monarch == sel ? nullptr : REMAP_DESAT},
      {ICON_INITIATIVE, t.initiative == sel ? nullptr : REMAP_DESAT},
      {ICON_CITY_BLESSING, (t.blessing >> sel) & 1 ? nullptr : REMAP_DESAT},
  };
  if (in.hold || millis() - lastInputAt > 12000) {
    go(ARENA);
    return;
  }
  if (in.turn || in.tap || in.press) lastInputAt = millis();
  int act = ringInput(in, P_N, pSel);
  if (act >= 0) {
    switch (act) {
      case P_BACK: audio::sfx(audio::SFX_BACK); go(ARENA); return;
      case P_POISON: counterKind = game::POISON; break;
      case P_ENERGY: counterKind = game::ENERGY; break;
      case P_EXP: counterKind = game::EXPERIENCE; break;
      case P_RAD: counterKind = game::RAD; break;
      case P_CMDR:
        if (cmdSrc < 0 || cmdSrc == sel || cmdSrc >= t.players) cmdSrc = game::nextAlive(sel);
        audio::sfx(audio::SFX_SELECT);
        go(CMDR);
        return;
      case P_MONARCH:
      case P_INITIATIVE: {
        game::beginChange();
        int8_t &holder = act == P_MONARCH ? t.monarch : t.initiative;
        bool taking = holder != sel;
        holder = taking ? sel : -1;
        game::endBatch();
        audio::sfx(taking ? audio::SFX_CROWN : audio::SFX_TOGGLE_OFF);
        seatPopAt[sel] = millis();
        if (taking) shake(3, 250);
        go(ARENA);
        return;
      }
      case P_BLESSING:
        game::beginChange();
        t.blessing ^= 1 << sel;
        audio::sfx((t.blessing >> sel) & 1 ? audio::SFX_TOGGLE_ON : audio::SFX_TOGGLE_OFF);
        return;
    }
    audio::sfx(audio::SFX_SELECT);
    popAt = 0;
    go(COUNTER);
    return;
  }

  bgSeat(sel);
  drawRing(items, P_N, pSel, seatRamp(sel));
  char label[16], sub[12] = "";
  static const char *names[P_N] = {"BACK", "POISON", "CMDR DMG", "ENERGY", "EXPERIENCE", "RAD",
                                   "MONARCH", "INITIATIVE", "BLESSING"};
  snprintf(label, sizeof label, "%s", names[pSel]);
  switch (pSel) {
    case P_POISON: snprintf(sub, sizeof sub, "%d", t.ctr[game::POISON][sel]); break;
    case P_ENERGY: snprintf(sub, sizeof sub, "%d", t.ctr[game::ENERGY][sel]); break;
    case P_EXP: snprintf(sub, sizeof sub, "%d", t.ctr[game::EXPERIENCE][sel]); break;
    case P_RAD: snprintf(sub, sizeof sub, "%d", t.ctr[game::RAD][sel]); break;
    case P_MONARCH: snprintf(sub, sizeof sub, "%s", t.monarch == sel ? "ON" : "OFF"); break;
    case P_INITIATIVE: snprintf(sub, sizeof sub, "%s", t.initiative == sel ? "ON" : "OFF"); break;
    case P_BLESSING: snprintf(sub, sizeof sub, "%s", (t.blessing >> sel) & 1 ? "ON" : "OFF"); break;
    default: break;
  }
  textC(label, 60, 66, 1, seatRemap(sel));
  if (sub[0]) textC(sub, 60, 78, 1, REMAP_GOLD);
}

// Counter screen (poison, energy, experience, rad) ----------------------------

static void screenCounter(const Input &in) {
  static const int icons[] = {ICON_POISON, ICON_ENERGY, ICON_EXPERIENCE, ICON_RAD};
  static const char *names[] = {"POISON", "ENERGY", "EXPERIENCE", "RAD"};
  const uint8_t *remaps[] = {REMAP_GREEN, REMAP_GOLD, REMAP_VIOLET, REMAP_ORANGE};
  uint8_t &v = t.ctr[counterKind][sel];
  if (in.turn) {
    int nv = constrain((int)v + in.turn, 0, 99);
    if (nv != v) {
      if (game::beginChange()) streak = 0;
      if (sgn(in.turn) != streakDir) streak = 0;
      streakDir = sgn(in.turn);
      v = nv;
      popAt = millis();
      popDir = counterKind == game::POISON ? -sgn(in.turn) : sgn(in.turn);
      if (counterKind == game::POISON && in.turn > 0) shake(1.5f + v * 0.3f, 200);
      audio::sfx(in.turn > 0 ? audio::SFX_STEP_UP : audio::SFX_STEP_DOWN, streak++);
      checkEliminations();
      if (screen != COUNTER) return;
    }
  }
  if (in.press || in.hold || in.tap) {
    audio::sfx(audio::SFX_BACK);
    go(ARENA);
    return;
  }
  bgSeat(sel);
  icon(icons[counterKind], 60 - 16, 5, 2);
  uint32_t since = millis() - popAt;
  const uint8_t *rm = since < 260 ? (popDir < 0 ? REMAP_RED : REMAP_GREEN) : remaps[counterKind];
  if (counterKind == game::POISON && since >= 260) rm = REMAP_GREEN;
  number(v, 60, 40 + popLift(since, 4), BIG, rm);
  char label[20];
  snprintf(label, sizeof label, "P%d %s", sel + 1, names[counterKind]);
  textC(label, 60, 92, 1, seatRemap(sel));
}

// Commander damage: ring of opponents, tap the source, knob the amount ------------

static void screenCmdr(const Input &in) {
  if (in.tap) {
    int s = seatAt(in.tx, in.ty, t.players);
    if (s >= 0 && s != sel) {
      cmdSrc = s;
      seatPopAt[s] = millis();
      audio::sfx(audio::SFX_MOVE);
    } else if (inCenter(in)) {
      audio::sfx(audio::SFX_BACK);
      go(ARENA);
      return;
    }
  }
  if (in.turn) {
    uint8_t &v = t.cmd[sel][cmdSrc];
    int nv = constrain((int)v + in.turn, 0, 99);
    int d = nv - v;
    if (d) {
      v = nv;
      changeLife(sel, -d, false);  // commander damage is also life loss
      audio::sfx(d > 0 ? audio::SFX_STEP_DOWN : audio::SFX_STEP_UP, streak);
      if (screen != CMDR) return;
    }
  }
  if (in.press || in.hold) {
    audio::sfx(audio::SFX_BACK);
    go(ARENA);
    return;
  }
  bgSeat(cmdSrc);
  int values[game::MAXP];
  for (int p = 0; p < t.players; ++p) values[p] = t.cmd[sel][p];
  drawSeats(false, cmdSrc, values, sel);
  drawFx(60, 60);
  char lb[24];
  snprintf(lb, sizeof lb, "FROM P%d", cmdSrc + 1);
  textC(lb, 60, 31, 1, seatRemap(cmdSrc));
  int v = t.cmd[sel][cmdSrc];
  number(v, 60, 42 + popLift(millis() - popAt, 4), MD, v >= 15 ? REMAP_RED : nullptr);
  if (multVisible()) drawMultChip(60 + numberWidth(v, MD) / 2 - 12, 35);
  snprintf(lb, sizeof lb, "P%d LIFE %d", sel + 1, t.life[sel]);
  textC(lb, 60, 81, 1, REMAP_RED);
}

// Table menu ------------------------------------------------------------------

enum TItem { T_BACK, T_DICE, T_COIN, T_STARTER, T_DAYNIGHT, T_UNDO, T_SETTINGS, T_NEW, T_N };
static int tSel = 0;
static void startFlip();
static int dieIdx = 5, dieCount = 1;
static void startRoll();

static void screenTMenu(const Input &in) {
  audio::setMood(2);
  RingItem items[T_N] = {
      {ICON_LIFE, nullptr},
      {ICON_D20, nullptr},
      {ICON_COIN, nullptr},
      {ICON_EXPERIENCE, REMAP_STAR_GOLD},
      {t.dayNight == game::DN_NIGHT ? ICON_NIGHT : ICON_DAY, t.dayNight ? nullptr : REMAP_DESAT},
      {ICON_UNDO, nullptr},
      {ICON_SETTINGS, nullptr},
      {ICON_TIMER, nullptr},
  };
  if (in.hold || millis() - lastInputAt > 12000) {
    go(ARENA);
    return;
  }
  if (in.turn || in.tap || in.press) lastInputAt = millis();
  int act = ringInput(in, T_N, tSel);
  if (act >= 0) {
    switch (act) {
      case T_BACK: audio::sfx(audio::SFX_BACK); go(ARENA); return;
      case T_DICE: audio::sfx(audio::SFX_SELECT); startRoll(); return;
      case T_COIN: audio::sfx(audio::SFX_SELECT); startFlip(); return;
      case T_STARTER: audio::sfx(audio::SFX_SELECT); startRoulette(); return;
      case T_DAYNIGHT:
        game::beginChange();
        game::endBatch();
        t.dayNight = t.dayNight == game::DN_DAY ? game::DN_NIGHT : game::DN_DAY;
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
        go(ARENA);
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
  static const char *names[T_N] = {"BACK", "DICE", "COIN", "WHO STARTS", "DAY/NIGHT", "UNDO",
                                   "SETTINGS", "NEW GAME"};
  char sub[12] = "";
  switch (tSel) {
    case T_DAYNIGHT:
      snprintf(sub, sizeof sub, "%s", t.dayNight == game::DN_OFF ? "OFF" : (t.dayNight == game::DN_DAY ? "DAY" : "NIGHT"));
      break;
    case T_STARTER: snprintf(sub, sizeof sub, "ROUND %d", t.round); break;
    default: break;
  }
  textC(names[tSel], 60, 66);
  if (sub[0]) textC(sub, 60, 78, 1, REMAP_GOLD);
}

// Settings ----------------------------------------------------------------------

enum SItem { S_BACK, S_MUSIC, S_VOLUME, S_OUTPUT, S_MULT, S_BRIGHT, S_CRT, S_ROTATE, S_KNOB, S_RESET, S_N };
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
      {ICON_LIFE, nullptr},
      {ICON_MUSIC, st.music ? nullptr : REMAP_DESAT},
      {ICON_SOUND, st.volume ? nullptr : REMAP_DESAT},
      {ICON_MUSIC, REMAP_GOLD},
      {ICON_ENERGY, REMAP_BOLT_RED},
      {ICON_DAY, nullptr},
      {ICON_SETTINGS, st.scanlines ? nullptr : REMAP_DESAT},
      {ICON_PLAYER, st.rotate ? nullptr : REMAP_DESAT},
      {ICON_UNDO, nullptr},
      {ICON_DEFEATED, nullptr},
  };
  if (in.hold || millis() - lastInputAt > 20000) {
    go(TMENU);
    return;
  }
  if (in.turn || in.tap || in.press) lastInputAt = millis();
  int act = ringInput(in, S_N, sSel);
  if (act >= 0) {
    bool on = true;
    switch (act) {
      case S_BACK: audio::sfx(audio::SFX_BACK); go(TMENU); return;
      case S_MUSIC: on = st.music = !st.music; break;
      case S_VOLUME: st.volume = (st.volume + 1) % 4; on = st.volume; break;
      case S_OUTPUT:  // CLASSIC -> SOFT -> UNIT SYNTH
        st.output = st.output == audio::OUT_BUZZER ? audio::OUT_SOFT
                    : st.output == audio::OUT_SOFT ? audio::OUT_SYNTH : audio::OUT_BUZZER;
        break;
      case S_MULT: st.multStep = st.multStep == 5 ? 10 : 5; break;
      case S_BRIGHT: st.brightness = (st.brightness + 1) % 4; break;
      case S_CRT: on = st.scanlines = !st.scanlines; break;
      case S_ROTATE: on = st.rotate = !st.rotate; break;
      case S_KNOB: st.knobReverse = !st.knobReverse; break;
      case S_RESET:
        if (millis() - resetArmedAt < 3000) {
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
  static const char *names[S_N] = {"BACK", "MUSIC", "VOLUME", "SPEAKER", "MULT STEP",
                                   "BRIGHTNESS", "CRT LINES", "AUTO-TURN", "KNOB DIR", "RESET"};
  char sub[16] = "";
  switch (sSel) {
    case S_MUSIC: snprintf(sub, sizeof sub, "%s", st.music ? "ON" : "OFF"); break;
    case S_VOLUME: snprintf(sub, sizeof sub, st.volume ? "%d/3" : "MUTE", st.volume); break;
    case S_OUTPUT:
      snprintf(sub, sizeof sub, "%s", st.output == audio::OUT_SYNTH ? "UNIT SYNTH" : st.output == audio::OUT_SOFT ? "SOFT" : "CLASSIC");
      break;
    case S_MULT: snprintf(sub, sizeof sub, "X%d", st.multStep); break;
    case S_BRIGHT: snprintf(sub, sizeof sub, "%d/4", st.brightness + 1); break;
    case S_CRT: snprintf(sub, sizeof sub, "%s", st.scanlines ? "ON" : "OFF"); break;
    case S_ROTATE: snprintf(sub, sizeof sub, "%s", st.rotate ? "ON" : "OFF"); break;
    case S_KNOB: snprintf(sub, sizeof sub, "%s", st.knobReverse ? "REVERSED" : "NORMAL"); break;
    case S_RESET: snprintf(sub, sizeof sub, "%s", millis() - resetArmedAt < 3000 ? "AGAIN?" : "DEFAULTS"); break;
    default: break;
  }
  textC(names[sSel], 60, 66);
  if (sub[0]) textC(sub, 60, 78, 1, sSel == S_MULT ? REMAP_RED : REMAP_GOLD);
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
    go(ARENA);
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
    go(ARENA);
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
  if (screen != ELIM) go(ARENA);
}

static void screenElim(const Input &in) {
  audio::setMood(1);
  uint32_t since = millis() - screenAt;
  if (since > 500 && (in.press || in.tap || in.hold || since > 5000)) {
    screen = ARENA;  // lets checkEliminations queue the next one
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
    go(ARENA);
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
  M5Dial.begin(cfg, true /*encoder*/, false /*RFID*/);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never block the render loop on an unread USB port
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lgfx::i2c::init(TOUCH_I2C_PORT, 11, 12);

  gfx::init();
  initRemaps();
  game::load();
  for (int p = 0; p < game::MAXP; ++p) shown[p] = t.life[p];
  for (int p = 0; p < t.players; ++p)
    if (game::dead(p)) elimMask |= 1 << p;
  victoryShown = game::alive() <= 1;
  sel = t.turn;

  audio::begin(BUZZER_PIN);
  applySettings();
  lastEnc = M5Dial.Encoder.read();
  go(TITLE);
  Serial.println("lifedial: ready");
}

static uint32_t fpsFrames = 0, fpsAt = 0;
static float fps = 0;

void loop() {
  Input in = pollInput();
  if (in.mult) multAt = millis();
  audio::update();

  switch (screen) {
    case TITLE: screenTitle(in); break;
    case SETUP_PLAYERS: screenSetupPlayers(in); break;
    case SETUP_LIFE: screenSetupLife(in); break;
    case STARTER: screenStarter(in); break;
    case ARENA: screenArena(in); break;
    case PMENU: screenPMenu(in); break;
    case TMENU: screenTMenu(in); break;
    case SETTINGS: screenSettings(in); break;
    case COUNTER: screenCounter(in); break;
    case CMDR: screenCmdr(in); break;
    case DICE: screenDice(in); break;
    case COIN: screenCoin(in); break;
    case ELIM: screenElim(in); break;
    case VICTORY: screenVictory(in); break;
  }
  // a screen may have switched mid-frame; draw the new one so nothing flashes
  static Screen drawn = TITLE;
  if (screen != drawn) {
    drawn = screen;
    Input none;
    switch (screen) {
      case TITLE: screenTitle(none); break;
      case SETUP_PLAYERS: screenSetupPlayers(none); break;
      case SETUP_LIFE: screenSetupLife(none); break;
      case STARTER: screenStarter(none); break;
      case ARENA: screenArena(none); break;
      case PMENU: screenPMenu(none); break;
      case TMENU: screenTMenu(none); break;
      case SETTINGS: screenSettings(none); break;
      case COUNTER: screenCounter(none); break;
      case CMDR: screenCmdr(none); break;
      case DICE: screenDice(none); break;
      case COIN: screenCoin(none); break;
      case ELIM: screenElim(none); break;
      case VICTORY: screenVictory(none); break;
    }
  }

  setRotation(game::settings.rotate && t.started && screen != TITLE ? faceRotation(sel) : 0);
  rot = game::settings.rotate && t.started && screen != TITLE ? faceRotation(sel) : 0;
  present();
  game::update();

  if (++fpsFrames == 60) {
    uint32_t now = millis();
    fps = 60000.0f / (now - fpsAt);
    fpsAt = now;
    fpsFrames = 0;
  }
  if (in.dump) dumpFramebuffer();
  if (in.state)
    Serial.printf("state screen=%s players=%d sel=%d turn=%d round=%d life=%d,%d,%d,%d,%d,%d,%d,%d "
                  "poison=%d monarch=%d alive=%d fps=%.1f\n",
                  SCREEN_NAMES[screen], t.players, sel, t.turn, t.round, t.life[0], t.life[1], t.life[2],
                  t.life[3], t.life[4], t.life[5], t.life[6], t.life[7], t.ctr[game::POISON][sel], t.monarch,
                  game::alive(), fps);
}
