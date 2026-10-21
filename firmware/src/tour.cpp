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
static uint32_t typedAt, idleAt, demoAt, doneAt, nopeAt, leaveAt, readyAt, bubbleAt;
static bool demoOn = false, firstDemo = false, nope = false;
static int lifeBefore = 40, multBefore = 1, amountBefore = 1;
static bool coachMode = false, sourceTurn = false;
static Chapter chapter = FULL;
static Step run[13];
static int runN = 0, runAt = 0, pips = 0;
// First act: how long the button has been down, the knob's net and total travel, and whether a
// short press already happened in the hold lesson.
static int held = 0, spun = 0, spunAbs = 0;
static bool longer = false;
static uint32_t fadeAt;
// Lesson done: Sol cheers and the lesson's progress pip lights with a short pop.
static const int DONE_MS = 1320, POP_MS = 250;
static const int TYPE_MS = 35, PUNCT_MS = 200, BUBBLE_MS = 300, READY_MS = 400, IDLE_MS = 6000;
// A recap shows the whole lit screen on its own first: the bubble would cover what it recaps.
static const int RECAP_MS = 1200;
static int bubbleMs = BUBBLE_MS;
static const int BASIC_TYPE_MS = 30, BASIC_IDLE_MS = 500;
static const int SPIN_GOAL = 6;           // detents of either direction to finish TURN
static const int DIAL_X = 28, DIAL_Y = 4; // the dial sprite; its screen centre is (60, 35)
static const int FACE_X = 60, FACE_Y = 35, BUTTON_Y = 57;
static View view = {OVERVIEW, 1, 0, 1, 0, false, false};
struct Line { const char *text, *key; };
struct Region { int x, y, r; };  // negative radii select number boxes
struct Scene {
  Line lines[4];
  int rows, cx, y;
  bool top, lit, travel;
  Region regions[8];
  int regionN;
  int x, sy, r;  // negative: number box, zero: no spot
  int demo;      // 1 TURN, 2 PRESS, 3 HOLD, 4 TAP
};
static Scene scene;
static Screen sceneScreen = OVERVIEW;
static uint8_t darker[64], ink[64], red[64], hot[64], gray[64], keyInk[64];  // hot: red on black
static uint8_t spot[N * N];  // 1 lit, 2..25 edge dash sectors
struct Dash { uint16_t i; uint8_t sector; };
static Dash dashes[2048];
static int dashN = 0;
static uint16_t radius2[N * N];  // doubled pixel centres, no per-frame sqrt
static ui::Point rim[360][4], pip[2][8];
static bool initialized = false;

static int age(uint32_t at) { return max(0, (int)(int32_t)(gfx::now() - at)); }
bool active() { return running; }
int step() { return running ? lesson : -1; }
int typing() { return running ? max(0, count - shown) : 0; }
int demo() { return demoOn ? scene.demo : 0; }
static bool basic() { return lesson < INTRO; }
int phase() { return lesson == LIFE ? changed : stage; }
bool celebrating() { return running && done && !leave; }
bool leaving() { return running && leave; }
bool coaching() { return coachMode; }
int pipCount() { return pips; }
static bool look() { return lesson == TABLE || lesson == SEAT; }
static bool explanation() { return (lesson == MULT && stage > 0) || (lesson == CMDR && stage == 5); }
static bool counted(int step) {
  return step == PICK || step == OPEN || step == LIFE || step == UNDO ||
         step == MULT || step == CMDR || step == HEART || step == MENU;
}
static int pipIndex() {
  if (!counted(lesson)) return -1;
  int n = 0;
  for (int i = 0; i < runAt; ++i) n += counted(run[i]);
  return n;
}
static void progress() {
  pips = 0;
  for (int i = 0; i < runN; ++i) pips += counted(run[i]);
  for (int top = 0; top < 2; ++top)
    for (int i = 0; i < pips; ++i) {
      float a = ((top ? -90 : 90) + (i - (pips - 1) * .5f) * 7 * (top ? 1 : -1)) * M_PI / 180;
      pip[top][i] = {(int)floorf(60 + cosf(a) * 51), (int)floorf(60 + sinf(a) * 51)};
    }
}
static Screen home() {
  switch (lesson) {
    case SEAT: case LIFE: case MULT: case CMDR: case HEART: return PLAYER;
    default: return OVERVIEW;
  }
}
static bool travel() {
  return !coachMode && lesson > INTRO && stage == 0 && !done && !changed && view.screen != home();
}

static void init() {
  if (initialized) return;
  initialized = true;
  for (int i = 0; i < 64; ++i) {
    darker[i] = keyInk[i] = i;
    ink[i] = i ? DARK : 0;
    red[i] = i ? 10 : 0;
    hot[i] = i ? 12 : 0;
    gray[i] = i ? MID : 0;
  }
  ink[PALE] = MID; red[PALE] = 9; hot[PALE] = 11; gray[PALE] = GRAY; keyInk[PALE] = LIGHT;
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
}

static void region(int x, int y, int r) {
  if (scene.regionN < 8) scene.regions[scene.regionN++] = {x, y, r};
}
static void mask() {
  memset(spot, 0, sizeof spot);
  dashN = 0;
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      int i = y * N + x;
      for (int k = 0; k < scene.regionN; ++k) {
        const Region &p = scene.regions[k];
        if (p.r < 0) {
          int y0 = p.r == -2 ? 30 : p.r == -3 ? 24 : p.r == -4 ? 5 : 20;
          int y1 = p.r == -2 ? 72 : p.r == -3 ? 76 : 61;
          if (x >= 31 && x <= 88 && y >= y0 && y <= y1) { spot[i] = 1; break; }
          if (x >= 30 && x <= 89 && y >= y0 - 1 && y <= y1 + 1)
            spot[i] = 2 + ((x + y) / 2 % 2);
        } else {
          int dx = x - p.x, dy = y - p.y, d = dx * dx + dy * dy;
          if (d <= p.r * p.r) { spot[i] = 1; break; }
          if (d * 100 <= (p.r * 10 + 12) * (p.r * 10 + 12))
            spot[i] = 2 + (int)((atan2f(dy, dx) + M_PI) * 24 / (2 * M_PI)) % 24;
        }
      }
      // Resolve the union before recording its edges: no dashes inside another region.
      if (spot[i] >= 2 && dashN < (int)(sizeof dashes / sizeof dashes[0]))
        dashes[dashN++] = {(uint16_t)i, (uint8_t)(spot[i] - 2)};
    }
}
static void script() {
  scene = {};
  scene.cx = 60; scene.y = 31; scene.rows = 3; scene.top = true;
  if (leave) {
    scene.lines[0] = {"LEAVE THE", nullptr}; scene.lines[1] = {"TOUR?", nullptr};
    scene.lines[2] = {"STAY", "PRESS"}; scene.lines[3] = {"LEAVE", "HOLD"};
    scene.rows = 4; scene.top = false; scene.y = 34;
  } else if (travel()) {
    scene.travel = true;
    if (view.screen == OVERVIEW) {
      scene.lines[0] = {"OPEN A", nullptr}; scene.lines[1] = {"PLAYER.", nullptr};
      scene.lines[2] = {"OPEN", "PRESS"};
      ui::Point p = ui::seatPos(view.seat, game::t.players);
      scene.x = p.x; scene.sy = p.y; scene.r = 13;
      scene.top = p.y > 60; scene.y = scene.top ? 31 : 48;
    } else {
      scene.lines[0] = {"BACK TO THE", nullptr}; scene.lines[1] = {"TABLE.", nullptr};
      scene.lines[2] = {"BACK", view.screen == TMENU ? "HOLD" : "PRESS"};
      scene.top = false; scene.y = 48;
    }
  } else switch (lesson) {
    // The first act talks on a black screen under the dial, no bubble, no Sol.
    case BASIC_PRESS:
      scene.lines[0] = {"PUSH THE RING", nullptr}; scene.lines[1] = {"RIGHT BELOW", nullptr};
      scene.rows = 2; scene.demo = 2; scene.x = FACE_X; scene.sy = BUTTON_Y; break;
    case BASIC_TURN:
      scene.lines[0] = {"NOW TWIST", nullptr}; scene.lines[1] = {"THE RING", nullptr};
      scene.rows = 2; scene.demo = 1; break;
    case BASIC_TAP:
      scene.lines[0] = {"THE SCREEN IS", nullptr}; scene.lines[1] = {"TOUCH. TAP IT", nullptr};
      scene.rows = 2; scene.demo = 4; scene.x = FACE_X; scene.sy = FACE_Y; break;
    case BASIC_HOLD:
      scene.lines[0] = {"PUSH AND HOLD", nullptr}; scene.lines[1] = {longer ? "A BIT LONGER" : "IT DOWN", nullptr};
      scene.rows = 2; scene.demo = 3; scene.x = FACE_X; scene.sy = BUTTON_Y; break;
    case INTRO:
      scene.lines[0] = {"GO", "PRESS"}; scene.rows = 1; break;
    case TABLE:
      scene.lines[0] = {stage == 0 ? "EACH CHIP IS" : "THAT IS THE", nullptr};
      scene.lines[1] = {stage == 0 ? "ONE PLAYER." : "WHOLE TABLE.", nullptr};
      scene.lines[2] = {"NEXT", "PRESS"}; scene.top = false; scene.y = stage == 0 ? 43 : 64;
      if (stage == 1) {
        scene.lines[0] = {"PICKED PLAYER", nullptr}; scene.lines[1] = {"SHOWS HERE.", nullptr};
        scene.lines[2] = {"NEXT", "PRESS"}; scene.y = 78;  // the overview number reaches below the seat chips
      }
      if (stage != 1) for (int i = 0; i < 4; ++i) {
        ui::Point p = ui::seatPos(i, 4); region(p.x, p.y, 13);
      }
      if (stage != 0) region(60, 42, -3);
      break;
    case SEAT:
      scene.lines[0] = {stage == 0 ? "THEIR NAME" : stage == 1 ? "THEIR TOOLS" : "LIFE UP TOP.", nullptr};
      scene.lines[1] = {stage == 0 ? "AND LIFE." : stage == 1 ? "LIVE BELOW." : "TOOLS BELOW.", nullptr};
      scene.lines[2] = {"NEXT", "PRESS"}; scene.top = stage == 1; scene.y = scene.top ? 25 : 64;
      if (stage != 1) region(60, 32, -4);
      if (stage != 0) for (int i = 0; i < 7; ++i) {
        ui::Point p = ui::handPos(i, false); region(p.x, p.y, 9);
      }
      break;
    case PICK: case OPEN: {
      scene.lines[0] = {lesson == PICK ? "EACH CHIP IS" : "NICE!", nullptr};
      scene.lines[1] = {lesson == PICK ? "A PLAYER." : "NOW OPEN IT.", nullptr};
      scene.lines[2] = {lesson == PICK ? "PICK" : "OPEN", lesson == PICK ? "TURN" : "PRESS"};
      ui::Point p = ui::seatPos(view.seat, game::t.players);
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
      if (stage > 0) {
        const char *multLine = game::settings.multStep == 5 ? "MOVES 5 NOW." :
                               game::settings.multStep == 10 ? "MOVES 10 NOW." : "MOVES 1 NOW.";
        scene.lines[0] = {stage == 1 ? "EACH CLICK" : "TAP AGAIN FOR", nullptr};
        scene.lines[1] = {stage == 1 ? multLine : "X1 X5 OR X10.", nullptr};
        scene.lines[2] = {stage == 1 ? "NEXT" : "OK", "PRESS"};
      }
      { ui::Point p = ui::handPos(4); scene.x = p.x; scene.sy = p.y; scene.r = 12; } break;
    case CMDR:
      if (stage == 5) {
        scene.lines[0] = {"21 FROM ONE", nullptr}; scene.lines[1] = {"CMDR IS OUT.", nullptr};
        scene.lines[2] = {"NEXT", "PRESS"}; scene.top = false; scene.y = 48;
      } else if (stage == 0) {
        scene.lines[0] = {"CMDR DAMAGE", nullptr}; scene.lines[1] = {"LIVES HERE.", nullptr};
        scene.lines[2] = {"CMDR", "TAP"}; scene.cx = 52; scene.y = 30;
        ui::Point p = ui::handPos(1); scene.x = p.x; scene.sy = p.y; scene.r = 12;
      } else if (stage <= 2) {
        scene.lines[0] = {stage == 1 ? "HOW MUCH" : "NEXT", stage == 1 ? "TURN" : "PRESS"};
        scene.rows = 1; scene.top = false; scene.y = 78;
        scene.r = -2;
      } else {
        scene.lines[0] = {"WHO HIT?", nullptr};
        scene.lines[1] = {stage == 3 ? "PICK" : "DEAL", stage == 3 ? "TURN" : "PRESS"};
        scene.rows = 2;
        ui::Point p = stage == 4 ? ui::Point{60, 77} : ui::seatPos(view.cmdSource, game::t.players);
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
  if (done && basic()) {
    // Name the input with the keycap every later prompt uses.
    static const char *const keys[] = {"PRESS", "TURN", "TAP", "HOLD"};
    scene.lines[0] = {"NICE! WHEN", nullptr}; scene.lines[1] = {"YOU SEE", nullptr};
    scene.lines[2] = {"DO IT", keys[lesson]}; scene.rows = 3;
  } else if (done && !leave) { scene.lines[0] = {"NICE!", nullptr}; scene.rows = 1; scene.r = scene.regionN = 0; }
  if (!scene.demo && scene.lines[scene.rows - 1].key) {
    const char *key = scene.lines[scene.rows - 1].key;
    scene.demo = !strcmp(key, "TURN") ? 1 : !strcmp(key, "PRESS") ? 2 : !strcmp(key, "HOLD") ? 3 : 4;
  }
  count = 0;
  for (int i = 0; i < scene.rows; ++i) {
    count += strlen(scene.lines[i].text);
    if (scene.lines[i].key) count += strlen(scene.lines[i].key);
  }
  if (scene.r) region(scene.x, scene.sy, scene.r);
  mask();
}
static void words() {
  script();
  shown = letters = 0; typedAt = idleAt = bubbleAt = gfx::now();
  bubbleMs = leave ? 0 : look() && stage == 2 ? RECAP_MS : BUBBLE_MS;  // leaving answers the tap at once
  if (!basic()) typedAt += bubbleMs;
  readyAt = 0; sceneScreen = view.screen;
  demoOn = firstDemo = false;
  audio::stopChatter();
}
static void begin(const View &v, int firstStage) {
  init(); progress();
  running = true; leave = done = changed = nope = sourceTurn = false;
  lesson = run[0]; stage = firstStage;
  held = spun = spunAbs = 0; longer = false;
  view = v;
  lifeBefore = game::t.life[v.seat]; multBefore = game::settings.multStep; amountBefore = v.cmdAmount;
  words();
  if (basic()) {
    // Starts on black: the dial fades in, then the words type.
    fadeAt = gfx::now(); typedAt = idleAt = fadeAt + 1200;
  }
}
void start(Chapter part) {
  if (running) return;
  static const Step core[] = {BASIC_PRESS, BASIC_TURN, BASIC_TAP, BASIC_HOLD, INTRO,
      TABLE, PICK, OPEN, SEAT, LIFE, UNDO, MENU, READY};
  chapter = part; coachMode = false; runAt = 0;
  int first = 0, n = 13;
  switch (part) {
    case INPUTS: n = 4; break;
    case TABLE_PART: first = 5; n = 3; break;
    case PLAYER_PART: first = 8; n = 3; break;
    case TABLE_MENU: first = 11; n = 1; break;
    default: break;
  }
  runN = n;
  memcpy(run, core + first, n * sizeof(Step));
  if (part == COMMANDER || part == BURN || part == MULTIPLIER) {
    runN = 1; run[0] = part == COMMANDER ? CMDR : part == BURN ? HEART : MULT;
  }
  game::beginPractice();
  begin({OVERVIEW, 1, 0, 1, 2, false, false}, 0);
}
static uint8_t toolBit(int tool) {
  return tool == CMDR ? TIP_CMDR : tool == HEART ? TIP_HEART : tool == MULT ? TIP_MULT : 0;
}
void coach(Step tool, const View &v) {
  uint8_t bit = toolBit(tool);
  if (running || game::practicing() || !bit || game::settings.hints == game::HINTS_OFF ||
      (game::settings.tipsSeen & bit)) return;
  coachMode = true; runAt = 0; runN = 1; run[0] = tool;
  begin(v, 1);  // the real screen already applied the activating input
}
static void finish(bool completed) {
  audio::stopChatter();
  if (coachMode) game::settings.tipsSeen |= toolBit(lesson);
  else {
    game::endPractice();
    if (chapter == FULL) game::settings.tipsSeen |= TIP_TOUR | (completed ? 7 : 0);
  }
  game::saveSettings();
  running = demoOn = false;
}
static void advance() {
  if (++runAt == runN) { finish(true); return; }
  lesson = run[runAt]; stage = 0; changed = false;
  lifeBefore = game::t.life[view.seat]; multBefore = game::settings.multStep; amountBefore = view.cmdAmount;
  words();
  if (lesson == INTRO) shown = count;
  if (lesson == READY) { game::newTable(4, 40); game::t.started = true; }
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
static bool near(const Input &in, int x, int y, int r) {
  return (in.tx - x) * (in.tx - x) + (in.ty - y) * (in.ty - y) <= r * r;
}
// First act: nothing reaches the screens underneath, and the input being taught counts even while
// the words are still typing, so someone who has never touched the dial is never ignored.
static void basicInput(const Input &in) {
  if (done) return;
  if (lesson == BASIC_PRESS && (in.press || in.hold)) got();
  else if (lesson == BASIC_TURN && in.turn && !in.press && !in.hold && !in.tap) {
    spun += in.turn; spunAbs += abs(in.turn);
    if (spunAbs >= SPIN_GOAL) got();
  } else if (lesson == BASIC_TAP && in.tap && near(in, FACE_X, FACE_Y, 18)) got();
  else if (lesson == BASIC_HOLD && in.hold) got();
  else {
    reject();
    if (lesson == BASIC_HOLD && in.press && !longer) { longer = true; words(); }
  }
}
void filter(Input &in, const View &v) {
  if (running) held = in.held;
  if (!running || !(in.turn || in.press || in.hold || in.tap)) return;
  view = v;
  if (sceneScreen != v.screen && !basic() && !done && !leave) words();
  idleAt = gfx::now(); demoOn = false; firstDemo = true;
  audio::stopChatter();
  bool swallow = true;
  if (basic()) { shown = count; basicInput(in); }
  else if (shown < count) {
    if ((in.press || in.tap) && age(bubbleAt) >= bubbleMs) { shown = count; readyAt = gfx::now(); firstDemo = false; }
  } else if ((lesson != INTRO || leave) && (!done || leave) && age(readyAt) < READY_MS) {
    // Let the finished words settle before accepting the move.
  } else if (in.tap && in.tx >= 46 && in.tx < 74 &&
           in.ty >= (lesson == INTRO && !leave ? 33 : scene.top ? 2 : 88) &&
           in.ty < (lesson == INTRO && !leave ? 61 : scene.top ? 30 : 116)) {
    leave = true; leaveAt = gfx::now(); words();
  } else if (leave) {
    if (in.hold) finish(false);
    else if (in.press) { leave = false; if (done) doneAt += age(leaveAt); words(); if (done) shown = count; }
    else reject();
  } else if (lesson == INTRO) {
    if (in.hold) finish(false);
    else if (in.press) advance();
    else reject();
  } else if (done) {
    // The card always gets its full dwell.
  } else if (scene.travel) {
    if (!v.busy) swallow = !(view.screen == TMENU ?
        in.hold && !in.turn && !in.press && !in.tap :
        in.press && !in.turn && !in.hold && !in.tap);
  } else if (look()) {
    if (in.press && !in.turn && !in.hold && !in.tap) {
      if (++stage == 3) advance();
      else words();
    }
  } else if (explanation()) {
    if (in.press && !in.turn && !in.hold && !in.tap) {
      if (lesson == MULT && stage == 1) substep(2);
      else got();
    }
  } else if (lesson == READY) {
    if (in.press) finish(true); else reject();
  } else if (!v.busy) {
    const char *key = scene.lines[scene.rows - 1].key;
    bool valid = key && ((!strcmp(key, "TURN") && in.turn && !in.press && !in.hold && !in.tap) ||
        (!strcmp(key, "PRESS") && in.press && !in.turn && !in.hold && !in.tap) ||
        (!strcmp(key, "HOLD") && in.hold && !in.turn && !in.press && !in.tap) ||
        (!strcmp(key, "TAP") && in.tap && !in.turn && !in.press && !in.hold &&
         (in.tx - scene.x) * (in.tx - scene.x) + (in.ty - scene.sy) * (in.ty - scene.sy) <= 100));
    if (valid) {
      if (in.turn && !coachMode) in.turn = in.turn > 0 ? 1 : -1;
      if (!coachMode && lesson == CMDR && stage == 1 && (v.cmdAmount + in.turn * game::settings.multStep < 1 ||
          v.cmdAmount + in.turn * game::settings.multStep > 99)) valid = false;
      if (lesson == HEART && stage == 1 && in.turn < 0) valid = false;
    }
    if (valid) {
      swallow = false;
      if (lesson == CMDR && stage == 3 && in.turn) sourceTurn = true;
    } else reject();
  }
  if (swallow) { in.turn = 0; in.press = in.hold = in.tap = false; }
}

static char character(int at) {
  for (int i = 0; i < scene.rows; ++i) {
    const Line &ln = scene.lines[i];
    int kw = ln.key ? strlen(ln.key) : 0, len = strlen(ln.text);
    if (at < kw) return ln.key[at];
    at -= kw;
    if (at < len) return ln.text[at];
    at -= len;
  }
  return 0;
}
static void type() {
  if (shown >= count) return;
  int n = shown;
  if (basic()) n = min(count, shown + age(typedAt) / BASIC_TYPE_MS);
  else while (n < count) {
    char prev = n ? character(n - 1) : 0;
    int delay = TYPE_MS + (prev == '.' || prev == '!' || prev == '?' ? PUNCT_MS : 0);
    if (age(typedAt) < delay) break;
    typedAt += delay; ++n;
  }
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
  if (basic()) typedAt += (n - shown) * BASIC_TYPE_MS;
  shown = n;
  if (shown == count) {
    readyAt = gfx::now();
    if (basic() && !leave) { demoAt = gfx::now(); demoOn = firstDemo = true; }
    else { firstDemo = false; idleAt = gfx::now(); }
  }
}
Screen update(const View &v) {
  if (!running) return v.screen;
  view = v;
  bool navigating = scene.travel;
  if (sceneScreen != v.screen && !basic() && !done && !leave) words();
  if (leave) { type(); return v.screen; }
  if (done) {
    if (age(doneAt) < (basic() ? 1900 : DONE_MS)) return v.screen;
    done = false;
    advance();
    return v.screen;
  }
  if (!navigating) {
    if (lesson == PICK && v.seat != 1) got();
    else if (lesson == OPEN && v.screen == PLAYER) { lifeBefore = game::t.life[v.seat]; got(); }
    else if (lesson == LIFE) {
      if (!changed && game::t.life[v.seat] != lifeBefore) { changed = true; words(); }
      else if (changed && v.screen == OVERVIEW) got();
    } else if (lesson == UNDO && !game::peekUndo()) got();
    else if (lesson == MULT && stage == 0 && game::settings.multStep != multBefore) substep(1);
    else if (lesson == CMDR) {
      if (stage == 0 && v.screen == CMDR_AMOUNT) { amountBefore = v.cmdAmount; substep(1); }
      else if (stage == 1 && v.cmdAmount != amountBefore) substep(2);
      else if (stage == 2 && v.screen == CMDR_SOURCE) substep(3);
      else if (stage == 3 && sourceTurn) substep(4);
      else if (stage == 4 && v.screen != CMDR_SOURCE && !v.busy) substep(5);
    } else if (lesson == HEART) {
      if (stage == 0 && v.burn) substep(1);
      else if (stage == 1 && v.burnAmount > 0) substep(2);
      else if (stage == 2 && !v.burn && v.screen != PLAYER) got();
    } else if (lesson == MENU && v.screen == TMENU) got();
  }
  type();
  if (nope && age(nopeAt) >= 300) nope = false;
  if (basic() && held) { demoOn = false; idleAt = gfx::now(); }  // your own finger is the demo
  if (!done && shown == count && lesson != INTRO && (basic() || age(readyAt) >= READY_MS)) {
    int duration = basic() ? (scene.demo == 1 ? 1680 : scene.demo == 3 ? 2500 : 1470) :
        demo() == 1 ? 840 : demo() == 2 ? 1270 : demo() == 3 ? 1990 : 1470;
    if (demoOn && age(demoAt) >= duration) demoOn = false;
    // The first act loops its demo almost back to back: nobody here knows the moves yet.
    if (!demoOn && (!firstDemo || age(idleAt) >= (basic() ? BASIC_IDLE_MS : IDLE_MS))) {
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
static void keyLine(const Line &ln, int cx, int y, int n, bool blink = false, const uint8_t *verb = red) {
  int kw = keyWidth(ln.key), kl = strlen(ln.key);
  int x = cx - (kw + 3 + width(ln.text)) / 2;
  rect(x, y, kw, 12, GRAY);
  rect(x + 1, y + 1, kw - 2, 10, SHADOW);
  if (!blink) {
    char key[6]; int len = min(5, min(kl, max(0, n)));
    memcpy(key, ln.key, len); key[len] = 0;
    text(key, x + 2, y + 1, 1, keyInk);
  }
  partial(ln.text, x + kw + 3, y + 3, n - kl, verb);
}
static int bubbleHeight() {
  int h = 3;
  for (int i = 0; i < scene.rows; ++i) h += scene.lines[i].key ? 14 : 9;
  return h;
}
static void bubble() {
  int w = 0, h = bubbleHeight();
  for (int i = 0; i < scene.rows; ++i) {
    const Line &ln = scene.lines[i];
    w = max(w, width(ln.text) + (ln.key ? keyWidth(ln.key) + 3 : 0));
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
  for (int y = 0; y < SOL_H; ++y) for (int x = 0; x < SOL_W; ++x) {
    int xx = 60 - SOL_W / 2 + x, yy = y0 + y;
    if (yy < 0 || yy >= N || radius2[yy * N + xx] > 112 * 112) continue;
    uint8_t c = SOL[pose][y * SOL_W + x];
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
// down: how long the fingertip stays pressed (HOLD keeps it down); ripple: a touch pops a ring.
static void finger(int ms, int down = 160, bool ripple = true) {
  // Fingertip coordinates, relative to the taught touch target.
  static const int path[][2] = {{44,39}, {28,25}, {14,13}, {6,6}, {2,2}, {1,1}};
  int dx = 70, dy = 99, pose = FINGER_POINT, r = 0;
  if (ms < 400) return;
  if (ms >= 700 + down) ms -= down - 160;
  if (ms < 700) { int i = (ms - 400) / 50; dx = path[i][0]; dy = path[i][1]; }
  else if (ms < 700 + down) { dx = 0; dy = 1; pose = FINGER_PRESS; r = ms < 790 ? 9 : 12; }
  else if (ms < 930) { dx = 1; dy = 2; r = 15; }
  else if (ms < 1230) { dx = 3; dy = 5; }
  else if (ms < 1470) { int i = 5 - (ms - 1230) / 40; dx = path[i][0] + 3; dy = path[i][1] + 5; }
  else return;
  if (r && ripple) ringAt(scene.x, scene.sy, r, r == 15 ? 27 : CREAM, false, true);
  blit(FINGER[pose], 16, 20, scene.x + dx - 4, scene.sy + dy - 1);
}
// Two stacked chevrons at the bottom edge, pointing at the real button under the screen.
static void chevrons() {
  int bob = gfx::now() / 160 % 4;
  bob = bob == 3 ? 1 : bob;
  for (int k = 0; k < 2; ++k) {
    int y = 100 + k * 5 + bob;
    uint8_t c = k ? 27 : 25;
    for (int i = 0; i < 4; ++i)
      for (int x : {-4 + i, -3 + i, 4 - i, 3 - i}) px(60 + x, y + i, c);
  }
}
// An arc around (cx, cy) from 12 o'clock, clockwise, `amount` of 360 degrees.
static void arc(int cx, int cy, int r, int amount, uint8_t c) {
  for (int a = 0; a < amount; a += 2) {
    float t = (a - 90) * M_PI / 180;
    px(cx + lroundf(cosf(t) * r), cy + lroundf(sinf(t) * r), c);
  }
}
static void basics() {
  memset(fb, 0, N * N);
  int ms = age(demoAt), kind = demo(), fade = lesson == BASIC_PRESS ? age(fadeAt) : 2000;
  if (fade < 500) return;  // it starts black
  // What the drawn dial is doing: your own input when there is some, the demo otherwise.
  bool demoDown = (kind == 2 && ms >= 700 && ms < 860) || (kind == 3 && ms >= 700 && ms < 1900);
  bool pushed = held > 0 || demoDown || (done && (lesson == BASIC_PRESS || lesson == BASIC_HOLD) && age(doneAt) < 300);
  int frame = DIAL_GRIP0 + ((spun % 4) + 4) % 4;
  if (kind == 1) frame = DIAL_GRIP0 + ms / 90 % 4;
  if (pushed) frame = DIAL_PRESS;
  static uint8_t dim2[64];
  for (int i = 0; i < 64; ++i) dim2[i] = darker[darker[i]];
  const uint8_t *fadeMap = fade < 750 ? dim2 : fade < 1000 ? darker : nullptr;
  int shakeX = nope && age(nopeAt) < 300 ? (gfx::now() / 50 % 2 ? 1 : -1) : 0;
  blit(DIAL[frame], DIAL_W, DIAL_H, DIAL_X + shakeX, DIAL_Y, 1, fadeMap);
  if (fadeMap) return;

  // the drawn dial's own screen
  if (lesson == BASIC_TURN) {
    char buf[6];
    snprintf(buf, sizeof buf, spun > 0 ? "+%d" : "%d", spun);
    textC(buf, FACE_X + shakeX, FACE_Y - 3, 1, spun > 0 ? gfx::seatRemap(2) : spun < 0 ? hot : nullptr);
  }
  if (lesson == BASIC_TAP && !done) {
    int pulse = gfx::now() / 300 % 2;
    ringAt(FACE_X, FACE_Y, 9 + pulse, 27, true);
    ringAt(FACE_X, FACE_Y, 2, 27);
  }
  if (lesson == BASIC_TAP && done && age(doneAt) < 400) ringAt(FACE_X, FACE_Y, 6 + age(doneAt) / 40, CREAM);
  int holdArc = lesson == BASIC_HOLD ? (done ? 360 : held ? min(360, held * 360 / 700) :
      kind == 3 && ms >= 700 && ms < 1900 ? min(360, (ms - 700) * 360 / 1000) : 0) : 0;
  if (holdArc) { arc(FACE_X, FACE_Y, 13, holdArc, 28); arc(FACE_X, FACE_Y, 12, holdArc, 26); }

  // the real bezel: comets show where the ring is, gold fills show how far you are
  if (kind == 1) comets((ms / 70) * 10);
  if (lesson == BASIC_TURN && spunAbs)
    for (int a = 0; a <= min(spunAbs, SPIN_GOAL) * 360 / SPIN_GOAL; ++a) rimDot(a - 90, 27, 2);
  if (holdArc) for (int a = 0; a <= holdArc; ++a) rimDot(a - 90, held || done ? 27 : 26, 2);
  if (done && age(doneAt) < 250) for (int a = 0; a < 360; ++a) rimDot(a, CREAM, 1);

  // words, then the keycap line once the move is learned
  int y = 74, n = shown;
  for (int i = 0; i < scene.rows; ++i) {
    const Line &ln = scene.lines[i];
    if (ln.key) { keyLine(ln, 60, y, n, false, hot); n -= strlen(ln.key); y += 14; }
    else { partial(ln.text, 60 - width(ln.text) / 2, y, n, nullptr); y += 9; }
    n -= strlen(ln.text);
  }
  if (!done && (lesson == BASIC_PRESS || lesson == BASIC_HOLD)) chevrons();
  if (kind == 2) finger(ms, 160, false);
  if (kind == 3) finger(ms, 1200, false);
  if (kind == 4) finger(ms);
}
void draw() {
  if (!running) return;
  if (basic()) { basics(); return; }
  int ms = age(demoAt), kind = demo();
  if (lesson == INTRO && !leave) {
    static const uint8_t neutral[] = {SHADOW, OUTLINE, DARK, MID, GRAY, LIGHT};
    levels(SWIRL_LV[gfx::now() / 100 % 24], neutral, MID);
    blit(SOL_CARD[0], 66, 88, 27, 16);
    int pose = nope && age(nopeAt) < 300 ? SOL_NOPE : gfx::now() % 3200 > 3050 ? SOL_BLINK : SOL_POINT;
    blit(SOL_RING[pose], SOL_RING_W, SOL_RING_H, 46, 33);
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
  if (!done && age(bubbleAt) < bubbleMs) return;
  if (kind == 1) comets((ms / 70) * 10);
  if (kind == 2 && ms >= 550 && ms < 780) ringAt(60, 60, ms < 620 ? 46 : ms < 700 ? 36 : 26, CREAM, true);
  int pose = shown < count ? ((gfx::now() / 90) % 2 ? SOL_TALK : SOL_TALK2) :
      gfx::now() % 3200 > 3050 ? SOL_BLINK : gfx::now() / 400 % 2 ? SOL_BOB : SOL_IDLE;
  if (lesson == OPEN || lesson == MULT) pose = shown < count ? pose : SOL_POINT;
  if (lesson == READY) pose = SOL_CHEER;
  if (leave || (nope && age(nopeAt) < 300)) pose = SOL_NOPE;
  if (done && !leave) pose = SOL_CHEER;
  // On top the card's name strip clears the bezel and its bottom tucks behind the bubble; below,
  // it sits under the bubble's tail so SOL stays readable, and the bezel crops its bottom.
  int solY = scene.top ? 5 : constrain(scene.y + bubbleHeight() + 4, 87, 95);
  if (!done && age(idleAt) >= 2500) solY += gfx::now() / 150 % 2 ? 1 : -1;
  sol(pose, solY);
  int pi = pipIndex();
  if (pi >= 0 && !leave) {
    int completed = pi + (done ? 1 : 0);
    for (int i = 0; i < pips; ++i) {
      ui::Point p = pip[!scene.top][i];
      uint8_t c = i < completed ? 26 : i == pi ? 11 : GRAY;
      if (done && i == pi && age(doneAt) < POP_MS)
        for (int k = 0; k < 16; ++k) px(p.x - 1 + k % 4, p.y - 1 + k / 4, CREAM);
      else for (int k = 0; k < 4; ++k) px(p.x + k % 2, p.y + k / 2, c);
    }
  }
  bubble();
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
