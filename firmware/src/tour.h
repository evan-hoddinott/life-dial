#pragma once
#include <stdint.h>

// Shared with the tour's input gate; screens still own every game action.
struct Input {
  int turn = 0;
  bool press = false, hold = false, tap = false;
  int tx = 0, ty = 0;
  int held = 0;  // ms the button has been down so far, 0 when up
  bool dump = false, state = false, tour = false;
};
enum Screen { TITLE, SETUP_PLAYERS, SETUP_LIFE, STARTER, OVERVIEW, PLAYER, MORE, TMENU,
              SETTINGS, CONTROLS, CMDR_AMOUNT, CMDR_SOURCE, DICE, COIN, ELIM, VICTORY, CMDR_MAP, SUMMARY, HELP };

namespace tour {
constexpr uint8_t TIP_TOUR = 8, TIP_CMDR = 16, TIP_HEART = 32, TIP_MULT = 64;
enum Chapter { FULL, INPUTS, TABLE_PART, PLAYER_PART, COMMANDER, BURN, MULTIPLIER, TABLE_MENU };
// BASIC_* is the first act: the dial's own inputs on a black screen, before Sol shows up.
enum Step { BASIC_PRESS, BASIC_TURN, BASIC_TAP, BASIC_HOLD, INTRO, TABLE, PICK, OPEN, SEAT, LIFE, UNDO, MULT, CMDR, HEART, MENU, READY };
struct View {
  Screen screen;
  int seat, burnAmount, cmdAmount, cmdSource;
  bool burn, busy;
};
void start(Chapter chapter = FULL);
void coach(Step tool, const View &v);
bool coaching();
int pipCount();
bool active();
int step();
int typing();
int phase();
bool celebrating();
int demo();
bool leaving();
void filter(Input &in, const View &v);
Screen update(const View &v);
void draw();
}  // namespace tour
