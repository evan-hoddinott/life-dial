// One LEDC voice, timestamped effects over a free-running music clock.
// Original composition: 16 bars in D minor, A/B sections, 92 BPM, swung 16ths.
// Bass and lead take turns; effects replace the voice until a fresh music step.
#include "audio.h"
#include <Arduino.h>
#include <math.h>

namespace audio {
namespace {

constexpr uint8_t RESOLUTION = 10;
constexpr float TAU = 6.28318530718f;
constexpr uint8_t PENTATONIC[] = {0, 2, 4, 7, 9};
constexpr uint16_t SFX_DUTY[] = {0, 48, 128, 512};
constexpr uint16_t MUSIC_DUTY[] = {0, 10, 28, 80};

struct Step {
  uint16_t hz;
  uint16_t ms;
  uint16_t endHz = 0;  // zero means hold; hz == 0 means rest
};

const Step SELECT[] = {{1319, 55}, {0, 20}, {1760, 85}};
const Step BACK[] = {{880, 55}, {659, 85}};
const Step MOVE[] = {{1568, 24}};
const Step PASS_TURN[] = {{440, 140, 2093}, {2349, 45}};
const Step ROULETTE[] = {{3136, 26}};
const Step FANFARE[] = {
  {1175, 100}, {0, 30}, {1480, 100}, {0, 30}, {1760, 120},
  {0, 40}, {2349, 180}, {2093, 100}, {2349, 300}
};
const Step DEFEAT[] = {
  {698, 180, 659}, {0, 40}, {587, 180, 554}, {0, 40},
  {440, 220, 349}, {294, 340, 147}
};
const Step VICTORY[] = {
  {1175, 120}, {0, 30}, {1480, 120}, {0, 30}, {1760, 180},
  {0, 60}, {2349, 240}, {2093, 120}, {1760, 120}, {0, 40},
  {1976, 160}, {2217, 160}, {2349, 580}, {0, 40}
};
const Step DICE_LAND[] = {{784, 45}, {0, 20}, {1175, 95}};
const Step CRIT_HIGH[] = {
  {1175, 55}, {1480, 55}, {1760, 55}, {2349, 70},
  {2960, 70}, {3520, 90}, {4699, 150}
};
const Step CRIT_LOW[] = {{220, 90, 164}, {155, 85, 110}, {104, 180, 55}};
const Step COIN_TICK[] = {{2637, 24, 2349}};
const Step COIN_LAND[] = {{3520, 35}, {0, 20}, {4699, 160, 4186}};
const Step CROWN[] = {{587, 120}, {740, 120}, {880, 280}};
const Step BIG_HIT[] = {
  {196, 110, 55}, {0, 20}, {98, 40, 147}, {73, 40, 110}, {55, 180, 38}
};
const Step UNDO[] = {{1760, 95, 440}, {440, 100, 1319}};
const Step TOGGLE_ON[] = {{988, 45}, {1480, 70}};
const Step TOGGLE_OFF[] = {{988, 45}, {659, 70}};

struct Bar {
  uint8_t bass[4];  // quarter notes, MIDI
  uint8_t lead[8];  // intervening swung 16ths; zero is a rest
};

// A: Dm9, Gm9, Bbmaj7, A7. B reaches Fmaj9 and Em7b5 before returning.
// Each bar has its own phrase; the rests leave room for the bass and clicks.
const Bar SCORE[] = {
  {{38, 45, 38, 48}, {0, 69, 72, 76, 0, 74, 69, 65}},
  {{38, 45, 41, 45}, {67, 0, 65, 69, 72, 0, 64, 0}},
  {{43, 50, 43, 53}, {70, 74, 0, 69, 65, 0, 67, 69}},
  {{43, 50, 46, 50}, {0, 77, 74, 70, 0, 69, 65, 0}},
  {{46, 53, 41, 53}, {69, 72, 0, 77, 76, 0, 72, 69}},
  {{46, 53, 45, 53}, {65, 0, 69, 72, 74, 72, 0, 67}},
  {{45, 52, 43, 49}, {64, 67, 73, 0, 76, 73, 70, 0}},
  {{45, 52, 40, 49}, {67, 0, 64, 61, 0, 69, 73, 0}},
  {{41, 48, 45, 52}, {76, 0, 79, 77, 72, 0, 69, 72}},
  {{41, 48, 40, 48}, {0, 76, 72, 69, 67, 69, 0, 65}},
  {{40, 46, 43, 50}, {70, 74, 77, 0, 76, 74, 70, 0}},
  {{45, 52, 43, 49}, {73, 76, 0, 79, 0, 76, 70, 67}},
  {{43, 50, 46, 53}, {74, 0, 77, 81, 79, 0, 77, 74}},
  {{46, 53, 45, 48}, {72, 69, 0, 65, 69, 0, 76, 72}},
  {{45, 52, 43, 49}, {73, 0, 76, 70, 67, 64, 0, 61}},
  {{38, 45, 41, 45}, {65, 69, 76, 74, 0, 72, 69, 0}}
};

int outputPin = -1;
bool attached = false;
bool effectsOn = true, musicOn = true;
uint8_t level = 2, mood = 0, pendingMood = 0;
uint32_t writtenHz = 0;
uint16_t writtenDuty = 0;

const Step *effect = nullptr;
uint8_t effectCount = 0, effectIndex = 0;
uint32_t effectStepUs = 0;
Step scratch[2];  // streak and random tick pitches
uint32_t randomState = 0x6d2b79f5;

uint8_t bar = 0;
uint32_t barStartUs = 0, musicStepUs = 0, musicGateUs = 0;
uint32_t musicResumeUs = 0, lastUpdateUs = 0;
bool haveMusicStep = false, musicWaiting = false, leadVoice = false;
float musicHz = 0.0f, wowPhase = 0.0f;

bool reached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}

float midiHz(int note) {
  return 440.0f * powf(2.0f, (note - 69) / 12.0f);
}

void output(float hz, bool isEffect) {
  if (!attached) return;
  uint16_t duty = isEffect ? SFX_DUTY[level] : MUSIC_DUTY[level];
  if (hz <= 0.0f || duty == 0) {
    if (writtenDuty != 0) ledcWrite(outputPin, 0);
    writtenDuty = 0;
    return;
  }
  uint32_t frequency = static_cast<uint32_t>(hz + 0.5f);
  if (frequency != writtenHz) {
    if (!ledcChangeFrequency(outputPin, frequency, RESOLUTION)) {
      ledcWrite(outputPin, 0);
      writtenDuty = 0;
      writtenHz = 0;
      return;
    }
    writtenHz = frequency;
  }
  if (duty != writtenDuty) ledcWrite(outputPin, duty);
  writtenDuty = duty;
}

uint32_t pairUs() {
  // A pair of 16ths: 92 BPM, or exactly 15% faster in danger.
  return mood == 1 ? 283554 : 326087;
}

void advanceMusic(uint32_t now) {
  uint32_t barUs = pairUs() * 8;
  if (now - barStartUs >= barUs) {
    barStartUs += barUs;
    bar = (bar + 1) % 16;
    mood = pendingMood;
    barUs = pairUs() * 8;
    // Skip missed bars without replaying notes after a long loop stall.
    uint32_t skipped = (now - barStartUs) / barUs;
    barStartUs += skipped * barUs;
    bar = (bar + skipped) % 16;
  }
  uint32_t pair = pairUs();
  uint32_t longUs = pair * 57 / 100;
  uint32_t elapsed = now - barStartUs;
  uint8_t slot = (elapsed / pair) * 2;
  uint32_t start = barStartUs + (elapsed / pair) * pair;
  bool odd = elapsed % pair >= longUs;
  if (odd) {
    ++slot;
    start += longUs;
  }
  if (haveMusicStep && start == musicStepUs) return;
  haveMusicStep = true;
  musicStepUs = start;
  uint32_t duration = odd ? pair - longUs : longUs;
  uint8_t note = 0;
  leadVoice = false;
  const Bar &phrase = SCORE[bar];
  if (mood == 2) {
    if (slot == 0) note = phrase.bass[0];
    if ((bar & 1) && slot == 11) {
      note = phrase.lead[5];
      leadVoice = true;
    }
  } else if (slot % 4 == 0 || (mood == 1 && slot % 4 == 2)) {
    note = phrase.bass[slot / 4];
  } else if (odd) {
    note = phrase.lead[slot / 2];
    leadVoice = true;
  }
  musicHz = note ? midiHz(note - (mood == 1 ? 1 : 0)) : 0.0f;
  // At least 24 ms of space at each step, even with jittery frame updates.
  musicGateUs = duration - 24000;
}

void advanceEffect(uint32_t now) {
  while (effect) {
    uint32_t duration = static_cast<uint32_t>(effect[effectIndex].ms) * 1000;
    if (now - effectStepUs < duration) return;
    effectStepUs += duration;
    if (++effectIndex == effectCount) {
      effect = nullptr;
      musicResumeUs = effectStepUs;
    }
  }
}

template <size_t N>
void play(const Step (&steps)[N]) {
  effect = steps;
  effectCount = N;
}

}  // namespace

void begin(int pin) {
  if (attached) {
    ledcWrite(outputPin, 0);
    ledcDetach(outputPin);
  }
  attached = false;
  outputPin = pin;
  if (pin >= 0 && pin <= 48) attached = ledcAttach(pin, 440, RESOLUTION);
  if (attached) ledcWrite(pin, 0);
  writtenDuty = 0;
  writtenHz = 0;
  effect = nullptr;
  bar = 0;
  mood = pendingMood;
  haveMusicStep = false;
  musicWaiting = false;
  wowPhase = 0.0f;
  barStartUs = lastUpdateUs = micros();
}

void update() {
  if (!attached) return;
  uint32_t now = micros();
  wowPhase = fmodf(wowPhase + (now - lastUpdateUs) * 0.0000003f, 1.0f);
  lastUpdateUs = now;
  advanceMusic(now);
  advanceEffect(now);
  if (effect) {
    const Step &step = effect[effectIndex];
    float hz = step.hz;
    if (hz && step.endHz) {
      float fraction = (now - effectStepUs) / (step.ms * 1000.0f);
      hz += (static_cast<float>(step.endHz) - hz) * fraction;
    }
    output(hz, true);
    return;
  }
  if (musicWaiting && reached(musicStepUs, musicResumeUs)) musicWaiting = false;
  if (!musicOn || musicWaiting || now - musicStepUs >= musicGateUs) {
    output(0, false);
    return;
  }
  float cents = 4.0f * sinf(TAU * wowPhase);
  if (leadVoice) cents += 12.0f * sinf(TAU * 0.000005f * (now - musicStepUs));
  output(musicHz * powf(2.0f, cents / 1200.0f), false);
}

void sfx(Sfx s, int streak) {
  if (!attached || !effectsOn) return;
  switch (s) {
    case SFX_STEP_UP:
    case SFX_STEP_DOWN: {
      int rung = streak < 0 ? 0 : (streak > 10 ? 10 : streak);
      int note = (s == SFX_STEP_UP ? 84 : 72) + 12 * (rung / 5) + PENTATONIC[rung % 5];
      uint16_t hz = static_cast<uint16_t>(midiHz(note) + 0.5f);
      if (s == SFX_STEP_UP) {
        scratch[0] = {hz, 30};
        effect = scratch;
        effectCount = 1;
      } else {
        scratch[0] = {static_cast<uint16_t>(hz * 0.985f), 16};
        scratch[1] = {static_cast<uint16_t>(hz * 1.008f), 16};
        play(scratch);
      }
      break;
    }
    case SFX_SELECT: play(SELECT); break;
    case SFX_BACK: play(BACK); break;
    case SFX_MOVE: play(MOVE); break;
    case SFX_PASS_TURN: play(PASS_TURN); break;
    case SFX_ROULETTE_TICK: play(ROULETTE); break;
    case SFX_FANFARE: play(FANFARE); break;
    case SFX_DEFEAT: play(DEFEAT); break;
    case SFX_VICTORY: play(VICTORY); break;
    case SFX_DICE_TICK:
      randomState ^= randomState << 13;
      randomState ^= randomState >> 17;
      randomState ^= randomState << 5;
      scratch[0] = {static_cast<uint16_t>(900 + randomState % 650), 28};
      effect = scratch;
      effectCount = 1;
      break;
    case SFX_DICE_LAND: play(DICE_LAND); break;
    case SFX_CRIT_HIGH: play(CRIT_HIGH); break;
    case SFX_CRIT_LOW: play(CRIT_LOW); break;
    case SFX_COIN_TICK: play(COIN_TICK); break;
    case SFX_COIN_LAND: play(COIN_LAND); break;
    case SFX_CROWN: play(CROWN); break;
    case SFX_BIG_HIT: play(BIG_HIT); break;
    case SFX_UNDO: play(UNDO); break;
    case SFX_TOGGLE_ON: play(TOGGLE_ON); break;
    case SFX_TOGGLE_OFF: play(TOGGLE_OFF); break;
    default: return;
  }
  effectIndex = 0;
  effectStepUs = micros();
  musicWaiting = true;
  update();  // Replace the old voice immediately, including between loop calls.
}

void setSfxEnabled(bool on) {
  effectsOn = on;
  if (!on && effect) {
    effect = nullptr;
    musicResumeUs = micros();
  }
  update();
}

bool sfxEnabled() { return effectsOn; }

void setMusicEnabled(bool on) {
  if (on && !musicOn) {
    musicWaiting = true;
    musicResumeUs = micros();
  }
  musicOn = on;
  update();
}

bool musicEnabled() { return musicOn; }

void setVolume(uint8_t value) {
  level = value > 3 ? 3 : value;
  update();
}

uint8_t volume() { return level; }

void setMood(uint8_t value) {
  update();  // Catch up first so a request cannot change a bar that already began.
  pendingMood = value > 2 ? 0 : value;
}

}  // namespace audio
