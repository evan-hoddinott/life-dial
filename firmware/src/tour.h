#pragma once
#include <stdint.h>

// Shared with the tour's input gate; screens still own every game action.
struct Input {
  int turn = 0;
  bool press = false, hold = false, tap = false;
  int tx = 0, ty = 0;
  bool dump = false, state = false, tour = false;
};
enum Screen { TITLE, SETUP_PLAYERS, SETUP_LIFE, STARTER, OVERVIEW, PLAYER, MORE, TMENU,
              SETTINGS, CONTROLS, CMDR_AMOUNT, CMDR_SOURCE, DICE, COIN, ELIM, VICTORY, CMDR_MAP, SUMMARY };

namespace tour {
constexpr uint8_t TIP_TOUR = 8;
enum Step { INTRO, PICK, OPEN, LIFE, UNDO, MULT, SWORD, HEART, MENU, READY };
struct View {
  Screen screen;
  int seat, burnAmount, cmdAmount, cmdSource;
  bool burn, busy;
};
void start();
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
