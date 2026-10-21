// Real audio engine with inert ESP peripherals; exercises voice ownership and MIDI.
#include "../../src/audio.cpp"
#include <cassert>
#include <iostream>
using namespace audio;
static void samples(int n) { for (int i = 0; i < n; ++i) sampleTick(nullptr, nullptr, nullptr); }
static bool message(uint8_t status, uint8_t a, uint8_t b) {
  for (size_t i = 0; i + 2 < midiBytes.size(); ++i)
    if (midiBytes[i] == status && midiBytes[i + 1] == a && midiBytes[i + 2] == b) return true;
  return false;
}
int main() {
  begin(3); setMusicEnabled(false);
  for (Output out : {OUT_BUZZER, OUT_SOFT, OUT_SYNTH}) {
    setOutput(out); setVolume(2);
    chatter('A'); uint8_t a = chatterNote; assert(a == 81);
    if (isBuzzer(out)) {
      assert(voices[0].pending && voices[0].next.chatter);
      assert(voices[0].next.gain == 18);
      samples(1); assert(voices[0].chatter);
    }
    stopChatter(); chatter('a'); assert(chatterNote == a);
    stopChatter(); chatter(' '); chatter('!'); assert(!chatterNote);
    chatter('B', '?'); samples(300);
    hostTime += 20; update(); assert(chatterBend == 2);
    if (isBuzzer(out)) assert(voices[0].increment == increments[chatterNote + 2]);
    hostTime += 20; update(); assert(!chatterNote);
    chatter('B', '!'); samples(300);
    hostTime += 20; update(); assert(chatterBend == -2);
    stopChatter();
    sfx(SFX_SELECT); const Step *fx = effect;
    Tone pending = voices[2].next;
    chatter('S'); assert(effect == fx && effectIndex == 0);
    if (isBuzzer(out)) assert(voices[2].next.increment == pending.increment);
    stopChatter(); assert(effect == fx);
    setVolume(0); chatter('A'); assert(!chatterNote);
    setVolume(1); chatter('A'); assert(chatterNote);
    if (isBuzzer(out)) assert(voices[0].next.gain == 36);
    setSfxEnabled(false); assert(!chatterNote); chatter('A'); assert(!chatterNote);
    setSfxEnabled(true);
  }
  // Chatter cannot steal the square buzzer even when its envelope exceeds the effect's.
  setOutput(OUT_BUZZER); setVolume(2); chatter('A'); samples(1);
  voices[0].stage = 2; voices[0].envelope = ENV_PEAK; voices[0].phase = 0; voices[0].increment = 0;
  voices[2].stage = 2; voices[2].pending = false; voices[2].samples = 100;
  voices[2].envelope = ENV_SUSTAIN; voices[2].phase = 0x80000000u; voices[2].increment = 0;
  GPIO.out_w1ts = GPIO.out_w1tc = 0; samples(1);
  assert(GPIO.out_w1tc == (1u << 3) && GPIO.out_w1ts == 0);
  // Synth chatter is square lead on music channel 0; game SFX remain on channel 3.
  setOutput(OUT_SYNTH); setVolume(2); midiBytes.clear();
  chatter('C', '?'); update();
  assert(message(0x90, 85, 34));
  hostTime += 20; update(); assert(message(0xe0, 0, 96));
  stopChatter(); update(); assert(message(0x80, 85, 0));
  for (uint8_t i = 0; i < 3; ++i) assert(!message(0xb3, 120, i));
  std::cout << "chatter audio passed\n";
}
