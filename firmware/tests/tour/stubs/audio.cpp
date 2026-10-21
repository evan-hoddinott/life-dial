#include "audio.h"
namespace audio {
static uint8_t vol = 2;
static bool music = false;
void begin(int) {}
void update() {}
void sfx(Sfx, int) {}
void setOutput(Output) {}
void setVolume(uint8_t n) { vol = n; }
uint8_t volume() { return vol; }
void setMusicEnabled(bool n) { music = n; }
bool musicEnabled() { return music; }
void setMood(uint8_t) {}
void chatter(char, char) {}
void stopChatter() {}
}
namespace encoder {
void begin(int, int) {}
int read() { return 0; }
}
