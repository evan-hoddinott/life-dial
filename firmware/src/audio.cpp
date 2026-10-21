// Three enveloped voices on the Dial buzzer, or polyphonic General MIDI
// through a Grove Unit Synth (SAM2695). The buzzer has two renderers sharing
// one 32 kHz timer ISR: CLASSIC drives the pin as a full-swing square wave of
// the loudest voice, with the envelope as pulse width (loud, no clicks);
// SOFT mixes sine voices into the sigma-delta modulator (gentler, quieter).
// Original score: 16 bars in D minor, A/B sections, 92 BPM, swung 16ths.
#include "audio.h"
#include <Arduino.h>
#include <math.h>
#include <driver/gpio.h>
#include <driver/gptimer.h>
#include <driver/sdm.h>
#include <driver/uart.h>
#include <esp_rom_gpio.h>
#include <hal/sdm_ll.h>
#include <soc/gpio_struct.h>
#include <soc/gpio_sig_map.h>
#include <soc/sdm_periph.h>

namespace audio {
namespace {

constexpr int SYNTH_TX_PIN = 2;  // Grove Port B G2 -> Unit Synth RX; G1 unused.
constexpr uint32_t SAMPLE_RATE = 32000;
// The buzzer driver cannot follow MHz pulses; 312.5 kHz is the SDM minimum.
constexpr uint32_t CARRIER_RATE = 312500;
constexpr uint32_t ATTACK_SAMPLES = SAMPLE_RATE * 5 / 1000;
constexpr int32_t ENV_PEAK = 16384;
constexpr int32_t ENV_SUSTAIN = 11264;
constexpr int32_t ATTACK_STEP = (ENV_PEAK + ATTACK_SAMPLES - 1) / ATTACK_SAMPLES;
constexpr int32_t RELEASE_STEP = 52;  // At most 16 ms from peak to silence.
constexpr uint8_t PENTATONIC[] = {0, 2, 4, 7, 9};
constexpr uint8_t LEAD_CH = 0, BASS_CH = 1, CHORD_CH = 2, SFX_CH = 3, DRUM_CH = 9;
// Programs use MIDI's zero-based numbering.
constexpr uint8_t ELECTRIC_PIANO = 4, FINGER_BASS = 33;
constexpr uint8_t CELESTA = 8, GLOCKENSPIEL = 9, MUSIC_BOX = 10;
constexpr uint8_t VIBRAPHONE = 11, TUBULAR_BELLS = 14, TIMPANI = 47;
constexpr uint8_t TRUMPET = 56, BRASS = 61, SYNTH_DRUM = 118;
constexpr uint8_t MIDI_VOLUME[] = {0, 36, 62, 86};

struct Step {
  uint8_t note;  // MIDI; zero is a rest. Short staircases replace piercing sweeps.
  uint16_t ms;
};

const Step SELECT[] = {{76, 65}, {0, 18}, {81, 95}};
const Step NOPE[] = {{72, 35}};
const Step BACK[] = {{81, 65}, {76, 95}};
const Step MOVE[] = {{79, 40}};
const Step PASS_TURN[] = {{74, 55}, {77, 55}, {81, 80}, {86, 55}};
const Step ROULETTE[] = {{86, 40}};
const Step FANFARE[] = {
  {74, 100}, {0, 30}, {78, 100}, {0, 30}, {81, 120},
  {0, 40}, {86, 180}, {84, 100}, {86, 300}
};
const Step DEFEAT[] = {{77, 180}, {76, 180}, {74, 220}, {69, 340}};
const Step VICTORY[] = {
  {74, 120}, {0, 30}, {78, 120}, {0, 30}, {81, 180},
  {0, 60}, {86, 240}, {84, 120}, {81, 120}, {0, 40},
  {83, 160}, {85, 160}, {86, 580}, {0, 40}
};
const Step DICE_LAND[] = {{79, 60}, {0, 20}, {86, 110}};
const Step CRIT_HIGH[] = {{74, 55}, {78, 55}, {81, 55}, {86, 65}, {90, 65}, {93, 110}};
const Step CRIT_LOW[] = {{55, 90}, {52, 85}, {50, 180}};
const Step COIN_TICK[] = {{88, 40}};
const Step COIN_LAND[] = {{93, 55}, {0, 20}, {98, 140}};
const Step CROWN[] = {{74, 120}, {78, 120}, {81, 280}};
const Step BIG_HIT[] = {{43, 100}, {0, 20}, {38, 70}, {36, 180}};
const Step UNDO[] = {{81, 60}, {76, 60}, {74, 60}, {79, 90}};
const Step TOGGLE_ON[] = {{83, 55}, {90, 85}};
const Step TOGGLE_OFF[] = {{83, 55}, {76, 85}};

struct Effect {
  const Step *steps;
  uint8_t count;
  uint8_t program;
};

template <size_t N>
constexpr Effect definition(const Step (&steps)[N], uint8_t program) {
  return {steps, static_cast<uint8_t>(N), program};
}

// Order matches Sfx, including placeholders for generated streak/random notes.
const Effect EFFECTS[] = {
  {nullptr, 0, VIBRAPHONE}, {nullptr, 0, CELESTA},
  definition(SELECT, VIBRAPHONE), definition(BACK, CELESTA),
  definition(MOVE, CELESTA), definition(PASS_TURN, VIBRAPHONE),
  definition(ROULETTE, MUSIC_BOX), definition(FANFARE, TRUMPET),
  definition(DEFEAT, ELECTRIC_PIANO), definition(VICTORY, BRASS),
  {nullptr, 0, VIBRAPHONE}, definition(DICE_LAND, VIBRAPHONE),
  definition(CRIT_HIGH, TUBULAR_BELLS), definition(CRIT_LOW, GLOCKENSPIEL),
  definition(COIN_TICK, MUSIC_BOX), definition(COIN_LAND, MUSIC_BOX),
  definition(CROWN, CELESTA), definition(BIG_HIT, TIMPANI),
  definition(UNDO, SYNTH_DRUM), definition(TOGGLE_ON, VIBRAPHONE),
  definition(TOGGLE_OFF, VIBRAPHONE), definition(NOPE, CELESTA)
};
static_assert(sizeof(EFFECTS) / sizeof(EFFECTS[0]) == SFX_NOPE + 1,
              "Every Sfx needs a definition");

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

// Chord voicings share the score's harmony; the buzzer uses only bass and lead.
const uint8_t CHORDS[][5] = {
  {50, 53, 57, 60, 64},  // Dm9
  {55, 58, 62, 65, 69},  // Gm9
  {58, 62, 65, 69, 0},   // Bbmaj7
  {57, 61, 64, 67, 0},   // A7
  {53, 57, 60, 64, 67},  // Fmaj9
  {52, 55, 58, 62, 0}    // Em7b5
};
const uint8_t HARMONY[] = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 3, 1, 2, 3, 0};

struct Tone {
  uint32_t increment;
  uint32_t samples;
  uint8_t gain;
  bool chatter = false;
};

struct Voice {
  uint32_t phase, increment, samples;
  int32_t envelope;
  uint8_t stage, gain;  // 0 idle, 1 attack, 2 decay/sustain, 3 release
  bool pending, chatter;
  Tone next;
};

// All ISR data stays in internal RAM, including the lookup table.
DRAM_ATTR int8_t sineTable[256];
DRAM_ATTR Voice voices[3] = {};
DRAM_ATTR portMUX_TYPE voiceMux = portMUX_INITIALIZER_UNLOCKED;
DRAM_ATTR int32_t master = 0, masterTarget = 512;
DRAM_ATTR int sdmIndex = 0;
DRAM_ATTR bool squareMode = true;
DRAM_ATTR uint32_t pinMask = 0;
uint32_t increments[128];
sdm_channel_handle_t modulator = nullptr;
gptimer_handle_t sampleTimer = nullptr;
bool timerEnabled = false, buzzerRunning = false, synthReady = false;
bool initialized = false;
int outputPin = -1;
Output selectedOutput = OUT_BUZZER;
bool effectsOn = true, musicOn = true;
uint8_t level = 2, mood = 0, pendingMood = 0;

constexpr uint16_t MIDI_QUEUE_SIZE = 1024;  // Power of two, byte ring.
uint8_t midiQueue[MIDI_QUEUE_SIZE];
uint16_t midiRead = 0, midiCount = 0;
bool volumeDirty = false, synthConfigDirty = false;
uint8_t effectProgram = VIBRAPHONE;
struct NoteOff {
  uint32_t deadline;
  uint8_t channel, note;
  bool active;
};
NoteOff noteOffs[32] = {};

const Step *effect = nullptr;
uint8_t effectCount = 0, effectIndex = 0;
uint32_t effectStepUs = 0;
Step scratch[2];
uint32_t randomState = 0x6d2b79f5;
uint8_t bar = 0, lastHat = 255;
uint32_t barStartUs = 0, musicStepUs = 0;
bool haveMusicStep = false;
uint32_t chatterAt = 0;
uint8_t chatterNote = 0;
int8_t chatterBend = 0;
char chatterEnding = 0;

bool isBuzzer(Output o) { return o == OUT_BUZZER || o == OUT_SOFT; }

bool reached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}

bool IRAM_ATTR sampleTick(gptimer_handle_t, const gptimer_alarm_event_data_t *, void *) {
  int32_t mixed = 0;
  portENTER_CRITICAL_ISR(&voiceMux);
  for (auto &v : voices) {
    if (v.stage == 0 && v.pending) {
      v.phase = 0;
      v.increment = v.next.increment;
      v.samples = v.next.samples;
      v.gain = v.next.gain;
      v.chatter = v.next.chatter;
      v.envelope = 0;
      v.stage = 1;
      v.pending = false;
    }
    if (v.stage == 0) continue;
    if (v.samples != 0) --v.samples;
    else v.stage = 3;
    if (v.stage == 1) {
      v.envelope += ATTACK_STEP;
      if (v.envelope >= ENV_PEAK) {
        v.envelope = ENV_PEAK;
        v.stage = 2;
      }
    } else if (v.stage == 2) {
      if (v.envelope > ENV_SUSTAIN) v.envelope -= 8;
    } else {
      v.envelope -= RELEASE_STEP;
      if (v.envelope <= 0) {
        v.envelope = 0;
        v.stage = 0;
      }
    }
    v.phase += v.increment;
    int32_t wave = v.chatter ? (v.phase & 0x80000000u ? 100 : -100) : sineTable[v.phase >> 24];
    int32_t sample = (wave * v.envelope) >> 14;
    mixed += (sample * v.gain) >> 7;
  }
  // Slew master changes, including mute, instead of stepping sample amplitude.
  if (master < masterTarget) ++master;
  else if (master > masterTarget) --master;

  if (squareMode) {
    // Loudest voice wins, effects (voice 2) first. Pulse width follows the
    // envelope and volume: 50% duty is the loudest a square wave gets.
    int pick = -1;
    int32_t best = 0;
    for (int i = 2; i >= 0; --i) {
      int32_t e = voices[i].stage ? voices[i].envelope : 0;
      if (voices[i].chatter && (voices[2].stage || voices[2].pending)) e = 0;
      if (e > best) { best = e; pick = i; }
    }
    bool high = false;
    if (pick >= 0) {
      uint32_t width = (static_cast<uint32_t>(best >> 7) * master) / 768;  // 0..128 of 256
      if (voices[pick].chatter) width = width * voices[pick].gain / 36;
      high = (voices[pick].phase >> 24) < width;
    }
    portEXIT_CRITICAL_ISR(&voiceMux);
    if (high) GPIO.out_w1ts = pinMask;
    else GPIO.out_w1tc = pinMask;
    return false;
  }
  mixed = (mixed * master) >> 8;
  if (mixed > 127) mixed = 127;
  if (mixed < -127) mixed = -127;
  portEXIT_CRITICAL_ISR(&voiceMux);

  // Arduino's prebuilt IDF lacks CONFIG_SDM_CTRL_FUNC_IN_IRAM. Use its inlined
  // LL register write, not the flash-resident sdm_channel_set_pulse_density().
  // begin() resolves the channel from GPIO routing; no private handle casting.
  sdm_ll_set_pulse_density(&SDM, sdmIndex, static_cast<int8_t>(mixed));
  return false;
}

void releaseVoice(uint8_t index) {
  portENTER_CRITICAL(&voiceMux);
  Voice &v = voices[index];
  v.pending = false;
  if (v.stage != 0) v.stage = 3;
  portEXIT_CRITICAL(&voiceMux);
}

void buzzerNote(uint8_t index, uint8_t note, uint32_t ms, uint8_t gain) {
  if (!buzzerRunning || note == 0) return;
  if (index == 2) {
    while (note < 72) note += 12;
    while (note > 98) note -= 12;  // Effects stay around 523..2349 Hz.
  } else if (index == 1) {
    note += 24;  // The piezo needs a mid-register bass, not sub-bass.
    if (note < 69) note += 12;
  } else if (note < 69) {
    note += 12;
  }
  if (ms < 24) ms = 24;
  Tone next = {increments[note], (ms - 16) * (SAMPLE_RATE / 1000), gain};
  portENTER_CRITICAL(&voiceMux);
  Voice &v = voices[index];
  v.next = next;
  v.pending = true;
  // Finish the old waveform's release before starting the replacement at zero.
  if (v.stage != 0) v.stage = 3;
  portEXIT_CRITICAL(&voiceMux);
}

void pumpMidi() {
  if (!synthReady || midiCount == 0) return;
  uint16_t bytes = MIDI_QUEUE_SIZE - midiRead;
  if (bytes > midiCount) bytes = midiCount;
  if (bytes > 128) bytes = 128;
  // HardwareSerial::write can wait for FIFO space. This IDF API never does;
  // Serial1 is started with no TX ring buffer, as uart_tx_chars requires.
  int sent = uart_tx_chars(UART_NUM_1,
                          reinterpret_cast<const char *>(midiQueue + midiRead), bytes);
  if (sent > 0) {
    midiRead = (midiRead + sent) & (MIDI_QUEUE_SIZE - 1);
    midiCount -= sent;
  }
}

void midiMessage(uint8_t status, uint8_t a, uint8_t b = 0) {
  uint8_t bytes = (status & 0xf0) == 0xc0 ? 2 : 3;
  if (MIDI_QUEUE_SIZE - midiCount < bytes) return;
  uint16_t tail = (midiRead + midiCount) & (MIDI_QUEUE_SIZE - 1);
  midiQueue[tail] = status;
  midiQueue[(tail + 1) & (MIDI_QUEUE_SIZE - 1)] = a;
  if (bytes == 3) midiQueue[(tail + 2) & (MIDI_QUEUE_SIZE - 1)] = b;
  midiCount += bytes;
}

void cc(uint8_t channel, uint8_t control, uint8_t value) {
  midiMessage(0xb0 | channel, control, value);
}

void allNotesOff() {
  // Discard stale queued note-ons before a switch/disable. A new status byte
  // also resynchronizes MIDI if a FIFO write split a previous message.
  midiRead = midiCount = 0;
  for (auto &off : noteOffs) off.active = false;
  for (uint8_t ch = 0; ch < 16; ++ch) {
    cc(ch, 123, 0);
    cc(ch, 120, 0);  // All sound off also kills instrument release/reverb tails.
  }
  // A reset can discard controllers/programs still waiting in the byte ring.
  // Reapply them before new notes, including after queue-overload recovery.
  volumeDirty = synthConfigDirty = true;
}

void stopMidiChannel(uint8_t channel) {
  if (MIDI_QUEUE_SIZE - midiCount < 102) {
    allNotesOff();  // Bounded recovery if the main loop starves MIDI delivery.
    return;
  }
  for (auto &off : noteOffs) {
    if (off.active && off.channel == channel) {
      midiMessage(0x80 | channel, off.note, 0);
      off.active = false;
    }
  }
  cc(channel, 123, 0);
  cc(channel, 120, 0);
}

void midiNote(uint8_t channel, uint8_t note, uint8_t velocity,
              uint32_t ms, uint32_t now) {
  if (!synthReady || note == 0) return;
  // Reserve enough queue space for every outstanding note-off and controllers.
  // Under overload drop new notes, never their eventual note-offs.
  if (MIDI_QUEUE_SIZE - midiCount < 192) return;
  NoteOff *slot = nullptr;
  for (auto &off : noteOffs) {
    if (off.active && off.channel == channel && off.note == note) {
      midiMessage(0x80 | channel, note, 0);
      slot = &off;
      break;
    }
    if (!off.active && !slot) slot = &off;
  }
  if (!slot) return;
  midiMessage(0x90 | channel, note, velocity);
  *slot = {now + ms * 1000, channel, note, true};
}

void advanceNoteOffs(uint32_t now) {
  for (auto &off : noteOffs) {
    if (!off.active || !reached(now, off.deadline)) continue;
    if (MIDI_QUEUE_SIZE - midiCount < 3) {
      allNotesOff();
      return;
    }
    midiMessage(0x80 | off.channel, off.note, 0);
    off.active = false;
  }
}

void applyMidiVolume() {
  if (!volumeDirty || MIDI_QUEUE_SIZE - midiCount < 48) return;
  for (uint8_t ch = 0; ch < 16; ++ch) cc(ch, 7, MIDI_VOLUME[level]);
  volumeDirty = false;
}

void applySynthConfig() {
  if (!synthConfigDirty || MIDI_QUEUE_SIZE - midiCount < 56) return;
  midiMessage(0xc0 | LEAD_CH, ELECTRIC_PIANO);
  midiMessage(0xc0 | BASS_CH, FINGER_BASS);
  midiMessage(0xc0 | CHORD_CH, ELECTRIC_PIANO);
  midiMessage(0xc0 | SFX_CH, effectProgram);
  for (uint8_t ch = 0; ch < 16; ++ch) cc(ch, 91, 8);  // A little room, no wash.
  synthConfigDirty = false;
}

void configureSynth() {
  effectProgram = VIBRAPHONE;
  allNotesOff();
  applySynthConfig();
  applyMidiVolume();
}

void stopBuzzer() {
  if (!buzzerRunning) return;
  gptimer_stop(sampleTimer);
  buzzerRunning = false;
  if (!squareMode) {
    sdm_channel_set_pulse_density(modulator, 0);
    sdm_channel_disable(modulator);
  }
  esp_rom_gpio_connect_out_signal(outputPin, SIG_GPIO_OUT_IDX, false, false);
  gpio_set_level(static_cast<gpio_num_t>(outputPin), 0);
}

void startBuzzer() {
  if (!modulator || !timerEnabled) return;
  portENTER_CRITICAL(&voiceMux);
  for (auto &v : voices) v = {};
  master = 0;
  masterTarget = level * 256;
  portEXIT_CRITICAL(&voiceMux);
  squareMode = selectedOutput == OUT_BUZZER;
  pinMask = 1u << outputPin;  // GPIO 3: within the low output register
  if (squareMode) {
    esp_rom_gpio_connect_out_signal(outputPin, SIG_GPIO_OUT_IDX, false, false);
    gpio_set_level(static_cast<gpio_num_t>(outputPin), 0);
  } else {
    esp_rom_gpio_connect_out_signal(outputPin,
      sigma_delta_periph_signals.channels[sdmIndex].sd_sig, false, false);
    if (sdm_channel_enable(modulator) != ESP_OK) return;
    sdm_channel_set_pulse_density(modulator, 0);
  }
  gptimer_set_raw_count(sampleTimer, 0);
  if (gptimer_start(sampleTimer) == ESP_OK) buzzerRunning = true;
  else if (!squareMode) sdm_channel_disable(modulator);
}

void reserveBuzzer() {
  if (!GPIO_IS_VALID_OUTPUT_GPIO(outputPin)) return;
  sdm_config_t config = {};
  config.gpio_num = outputPin;
  config.clk_src = SDM_CLK_SRC_DEFAULT;
  config.sample_rate_hz = CARRIER_RATE;
  esp_err_t result = sdm_new_channel(&config, &modulator);
  if (result != ESP_OK) {
    log_e("Audio SDM allocation failed: %s", esp_err_to_name(result));
    return;
  }
  int signal = GPIO.func_out_sel_cfg[outputPin].func_sel;
  sdmIndex = -1;
  for (int i = 0; i < SOC_SDM_CHANNELS_PER_GROUP; ++i) {
    if (sigma_delta_periph_signals.channels[i].sd_sig == signal) sdmIndex = i;
  }
  if (sdmIndex < 0) {
    log_e("Audio SDM GPIO route not found");
    sdm_del_channel(modulator);
    modulator = nullptr;
    return;
  }
  gptimer_config_t timerConfig = {};
  timerConfig.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  timerConfig.direction = GPTIMER_COUNT_UP;
  timerConfig.resolution_hz = 1000000;
  timerConfig.intr_priority = 1;
  result = gptimer_new_timer(&timerConfig, &sampleTimer);
  gptimer_event_callbacks_t callbacks = {};
  callbacks.on_alarm = sampleTick;
  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = 1000000 / SAMPLE_RATE;
  alarm.flags.auto_reload_on_alarm = true;
  if (result == ESP_OK) result = gptimer_register_event_callbacks(sampleTimer, &callbacks, nullptr);
  if (result == ESP_OK) result = gptimer_set_alarm_action(sampleTimer, &alarm);
  // Enable once here: lazy interrupt allocation must happen during begin().
  if (result == ESP_OK) result = gptimer_enable(sampleTimer);
  timerEnabled = result == ESP_OK;
  if (!timerEnabled) log_e("Audio timer setup failed: %s", esp_err_to_name(result));
  esp_rom_gpio_connect_out_signal(outputPin, SIG_GPIO_OUT_IDX, false, false);
  gpio_set_level(static_cast<gpio_num_t>(outputPin), 0);
}

uint32_t pairUs() {
  return mood == 1 ? 283554 : 326087;  // Pair of 16ths; danger is 15% faster.
}

void playDrums(uint32_t now, uint32_t elapsed, uint32_t pair) {
  if (selectedOutput != OUT_SYNTH || mood == 2) return;
  uint32_t beat = pair * 2;
  uint8_t hat = (elapsed / beat) * 2;
  if (elapsed % beat >= beat * 57 / 100) ++hat;
  if (hat == lastHat) return;
  lastHat = hat;
  midiNote(DRUM_CH, 42, hat & 1 ? 30 : 40, 38, now);
  if ((hat & 1) == 0) {
    bool backbeat = (hat / 2) & 1;
    midiNote(DRUM_CH, backbeat ? 37 : 36, backbeat ? 48 : 56, 75, now);
  }
}

void advanceMusic(uint32_t now) {
  uint32_t barUs = pairUs() * 8;
  if (now - barStartUs >= barUs) {
    barStartUs += barUs;
    bar = (bar + 1) % 16;
    mood = pendingMood;
    barUs = pairUs() * 8;
    uint32_t skipped = (now - barStartUs) / barUs;
    barStartUs += skipped * barUs;
    bar = (bar + skipped) % 16;
    haveMusicStep = false;
    lastHat = 255;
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
  if (musicOn && level) playDrums(now, elapsed, pair);
  if (haveMusicStep && start == musicStepUs) return;
  haveMusicStep = true;
  musicStepUs = start;
  if (!musicOn || !level) return;
  const Bar &phrase = SCORE[bar];
  uint32_t age = now - start;
  uint32_t duration = odd ? pair - longUs : longUs;
  uint32_t gateMs = (duration - age) / 1000;
  if (gateMs < 24) return;  // Don't replay stale notes after a frame stall.
  int transpose = mood == 1 ? -1 : 0;
  bool bassBeat = slot % 4 == 0 || (mood == 1 && slot % 4 == 2);
  if (mood == 2) bassBeat = slot == 0;
  if (bassBeat) {
    uint8_t note = phrase.bass[slot / 4] + transpose;
    uint32_t bassMs = (pair * 3 / 2 - age) / 1000;
    if (isBuzzer(selectedOutput)) buzzerNote(1, note, bassMs, 10);
    else {
      midiNote(BASS_CH, note, 62, bassMs, now);
      if (slot % 4 == 0) {
        for (uint8_t tone : CHORDS[HARMONY[bar]]) {
          if (tone) midiNote(CHORD_CH, tone + transpose, mood == 2 ? 30 : 42, bassMs, now);
        }
      }
    }
  }
  bool leadBeat = mood == 2 ? ((bar & 1) && slot == 11) : odd;
  if (leadBeat && phrase.lead[slot / 2] && !chatterNote) {
    uint8_t note = phrase.lead[slot / 2] + transpose;
    if (isBuzzer(selectedOutput)) buzzerNote(0, note, gateMs, 16);
    else midiNote(LEAD_CH, note, 65, gateMs > 35 ? gateMs - 12 : gateMs, now);
  }
}

void renderEffectStep(uint32_t now) {
  const Step &step = effect[effectIndex];
  uint32_t ageMs = (now - effectStepUs) / 1000;
  if (step.note == 0 || ageMs >= step.ms) return;
  uint32_t remaining = step.ms - ageMs;
  if (isBuzzer(selectedOutput)) buzzerNote(2, step.note, remaining, 36);
  else midiNote(SFX_CH, step.note, 78, remaining, now);
}

void advanceEffect(uint32_t now) {
  bool changed = false;
  // Finite effect length bounds this catch-up even after a long loop stall.
  while (effect) {
    uint32_t duration = static_cast<uint32_t>(effect[effectIndex].ms) * 1000;
    if (now - effectStepUs < duration) break;
    effectStepUs += duration;
    changed = true;
    if (++effectIndex == effectCount) effect = nullptr;
  }
  if (changed && effect) renderEffectStep(now);
}

}  // namespace

void begin(int pin) {
  // Repeated begin() is allowed; allocation/reallocation is confined here.
  if (initialized) {
    stopBuzzer();
    if (synthReady) {
      allNotesOff();
      pumpMidi();
      // Keep the UART and pending shutdown bytes alive; never flush/wait here.
    }
    if (sampleTimer) {
      if (timerEnabled) gptimer_disable(sampleTimer);
      gptimer_del_timer(sampleTimer);
    }
    if (modulator) sdm_del_channel(modulator);
  }
  modulator = nullptr;
  sampleTimer = nullptr;
  timerEnabled = false;
  outputPin = pin;
  for (int i = 0; i < 256; ++i) {
    sineTable[i] = static_cast<int8_t>(lroundf(127.0f * sinf(i * 6.28318530718f / 256)));
  }
  for (int note = 0; note < 128; ++note) {
    float hz = 440.0f * powf(2.0f, (note - 69) / 12.0f);
    increments[note] = static_cast<uint32_t>(hz * (4294967296.0 / SAMPLE_RATE));
  }
  // Serial1 is HardwareSerial(1). Keep it reserved while using the buzzer so
  // setOutput() never allocates drivers, queues, tasks or interrupts.
  if (!synthReady) {
    Serial1.setTxBufferSize(0);
    Serial1.begin(31250, SERIAL_8N1, -1, SYNTH_TX_PIN);
    synthReady = static_cast<bool>(Serial1);
    if (!synthReady) log_e("Audio MIDI UART initialization failed");
  }
  reserveBuzzer();
  initialized = true;
  effect = nullptr;
  bar = 0;
  mood = pendingMood;
  haveMusicStep = false;
  lastHat = 255;
  barStartUs = micros();
  if (isBuzzer(selectedOutput)) startBuzzer();
  else if (synthReady) configureSynth();
}

void stopChatter() {
  if (!chatterNote) return;
  if (isBuzzer(selectedOutput)) releaseVoice(0);
  else if (initialized && synthReady) {
    midiMessage(0x80 | LEAD_CH, chatterNote, 0);
    for (auto &off : noteOffs)
      if (off.channel == LEAD_CH && off.note == chatterNote) off.active = false;
    midiMessage(0xe0 | LEAD_CH, 0, 64);
    midiMessage(0xc0 | LEAD_CH, ELECTRIC_PIANO);
  }
  chatterNote = 0;
}

void chatter(char c, char lineEnd) {
  if (c < 'A' || c > 'Z') {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    else return;
  }
  if (!initialized || !effectsOn || !level) return;
  stopChatter();
  chatterNote = 81 + PENTATONIC[(c - 'A') % 5];
  chatterAt = micros();
  chatterBend = 0;
  chatterEnding = lineEnd;
  uint8_t quiet = level > 1 ? level - 1 : 1;
  uint8_t gain = 36 * quiet / level;
  if (isBuzzer(selectedOutput)) {
    Tone next = {increments[chatterNote], 14 * (SAMPLE_RATE / 1000), gain, true};
    portENTER_CRITICAL(&voiceMux);
    voices[0].next = next;
    voices[0].pending = true;
    if (voices[0].stage) voices[0].stage = 3;
    portEXIT_CRITICAL(&voiceMux);
  } else {
    midiMessage(0xc0 | LEAD_CH, 80);  // Square lead, on the music voice.
    midiNote(LEAD_CH, chatterNote, 60 * MIDI_VOLUME[quiet] / MIDI_VOLUME[level], 30, chatterAt);
  }
}

void update() {
  if (!initialized) return;
  uint32_t now = micros();
  if (chatterNote) {
    uint32_t age = now - chatterAt;
    if (age >= 30000) stopChatter();
    else if (age >= 15000 && chatterEnding && !chatterBend) {
      chatterBend = chatterEnding == '?' ? 2 : -2;
      if (isBuzzer(selectedOutput)) {
        portENTER_CRITICAL(&voiceMux);
        voices[0].increment = increments[chatterNote + chatterBend];
        portEXIT_CRITICAL(&voiceMux);
      } else midiMessage(0xe0 | LEAD_CH, 0, chatterBend > 0 ? 96 : 32);
    }
  }
  pumpMidi();  // Also drains all-notes-off after switching to the buzzer.
  advanceNoteOffs(now);
  if (selectedOutput == OUT_SYNTH && synthReady) {
    applySynthConfig();
    applyMidiVolume();
  }
  advanceMusic(now);
  advanceEffect(now);
  pumpMidi();
}

void sfx(Sfx s, int streak) {
  if (!initialized || !effectsOn || !level || static_cast<unsigned>(s) >= sizeof(EFFECTS) / sizeof(EFFECTS[0])) return;
  const Effect &spec = EFFECTS[s];
  effect = spec.steps;
  effectCount = spec.count;
  if (s == SFX_STEP_UP || s == SFX_STEP_DOWN) {
    int rung = streak < 0 ? 0 : (streak > 10 ? 10 : streak);
    uint8_t note = (s == SFX_STEP_UP ? 74 : 72) + 12 * (rung / 5) + PENTATONIC[rung % 5];
    scratch[0] = {note, 60};
    scratch[1] = {note, 48};
    effect = scratch;
    effectCount = s == SFX_STEP_UP ? 1 : 2;
  } else if (s == SFX_DICE_TICK) {
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    scratch[0] = {static_cast<uint8_t>(78 + randomState % 9), 42};
    effect = scratch;
    effectCount = 1;
  }
  if (selectedOutput == OUT_SYNTH) {
    stopMidiChannel(SFX_CH);
    effectProgram = spec.program;
    midiMessage(0xc0 | SFX_CH, spec.program);
  } else {
    releaseVoice(2);
  }
  effectIndex = 0;
  effectStepUs = micros();
  renderEffectStep(effectStepUs);
  pumpMidi();
}

void setOutput(Output o) {
  if ((o != OUT_BUZZER && o != OUT_SYNTH && o != OUT_SOFT) || o == selectedOutput) return;
  stopChatter();
  if (initialized) {
    stopBuzzer();
    if (selectedOutput == OUT_SYNTH && synthReady) allNotesOff();
  }
  selectedOutput = o;
  effect = nullptr;
  haveMusicStep = false;
  lastHat = 255;
  if (!initialized) return;
  if (isBuzzer(o)) startBuzzer();
  else if (synthReady) configureSynth();
  pumpMidi();
}

Output output() { return selectedOutput; }

void setSfxEnabled(bool on) {
  effectsOn = on;
  if (!on) {
    stopChatter();
    effect = nullptr;
    releaseVoice(2);
    if (initialized && selectedOutput == OUT_SYNTH && synthReady) stopMidiChannel(SFX_CH);
  }
}

bool sfxEnabled() { return effectsOn; }

void setMusicEnabled(bool on) {
  if (musicOn == on) return;
  musicOn = on;
  haveMusicStep = false;
  lastHat = 255;
  if (!on) {
    stopChatter();
    releaseVoice(0);
    releaseVoice(1);
    if (initialized && selectedOutput == OUT_SYNTH && synthReady) {
      allNotesOff();
      effect = nullptr;
      pumpMidi();
    }
  }
}

bool musicEnabled() { return musicOn; }

void setVolume(uint8_t value) {
  level = value > 3 ? 3 : value;
  portENTER_CRITICAL(&voiceMux);
  masterTarget = level * 256;
  portEXIT_CRITICAL(&voiceMux);
  volumeDirty = true;
  if (!level) {
    stopChatter();
    effect = nullptr;
    releaseVoice(0);
    releaseVoice(1);
    releaseVoice(2);
    if (initialized && selectedOutput == OUT_SYNTH && synthReady) configureSynth();
  }
}

uint8_t volume() { return level; }

void setMood(uint8_t value) {
  update();  // Apply mood changes at the next bar, after catching up the clock.
  pendingMood = value > 2 ? 0 : value;
}

}  // namespace audio
