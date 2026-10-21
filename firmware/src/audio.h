#pragma once
#include <stdint.h>

// Three-voice buzzer (square or sine) or Grove MIDI synth; one shared score and effects.
namespace audio {
enum Output : uint8_t { OUT_BUZZER, OUT_SYNTH, OUT_SOFT };  // BUZZER = loud square, SOFT = sine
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
  SFX_NOPE,
};
void begin(int pin);
void update();
void chatter(char c, char lineEnd = 0);  // final voiced letter: lineEnd is ? or !
void stopChatter();
void setOutput(Output o);  // default OUT_BUZZER; resources reserved by begin()
Output output();
void sfx(Sfx s, int streak = 0);
void setSfxEnabled(bool on);
bool sfxEnabled();
void setMusicEnabled(bool on);
bool musicEnabled();
void setVolume(uint8_t level);  // 0..3; default 2
uint8_t volume();
void setMood(uint8_t mood);  // 0 normal, 1 danger, 2 menu; next bar
}
