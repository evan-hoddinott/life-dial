#pragma once
#include <stdint.h>

namespace audio {
enum Sfx : uint8_t {
  SFX_STEP_UP,
  SFX_STEP_DOWN,
  SFX_SELECT,
  SFX_BACK,
  SFX_MOVE,
  SFX_PASS_TURN,
  SFX_ROULETTE_TICK,
  SFX_FANFARE,
  SFX_DEFEAT,
  SFX_VICTORY,
  SFX_DICE_TICK,
  SFX_DICE_LAND,
  SFX_CRIT_HIGH,
  SFX_CRIT_LOW,
  SFX_COIN_TICK,
  SFX_COIN_LAND,
  SFX_CROWN,
  SFX_BIG_HIT,
  SFX_UNDO,
  SFX_TOGGLE_ON,
  SFX_TOGGLE_OFF,
};
void begin(int pin);
void update();
void sfx(Sfx s, int streak = 0);
void setSfxEnabled(bool on);
bool sfxEnabled();
void setMusicEnabled(bool on);
bool musicEnabled();
void setVolume(uint8_t level);  // 0..3; default 2
uint8_t volume();
void setMood(uint8_t mood);  // 0 normal, 1 danger, 2 menu; next bar
}
