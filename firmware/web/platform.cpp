// Browser entry point: runs the unmodified firmware (main.cpp setup/loop) once
// per animation frame and exposes the Dial's inputs, screen and buzzer to JS.
#include <emscripten.h>
#include "esp.h"
#include "encoder.h"
#include "game.h"

void setup();
void loop();

EM_JS(int, web_prefs_get, (const char *key, void *dst, int n), {
  let hex = null;
  try { hex = localStorage.getItem("lifedial." + UTF8ToString(key)); } catch (e) {}
  if (!hex || hex.length != n * 2) return 0;
  for (let i = 0; i < n; ++i) HEAPU8[dst + i] = parseInt(hex.substr(i * 2, 2), 16);
  return n;
});
EM_JS(void, web_prefs_put, (const char *key, const void *src, int n), {
  let hex = "";
  for (let i = 0; i < n; ++i) hex += HEAPU8[src + i].toString(16).padStart(2, "0");
  try { localStorage.setItem("lifedial." + UTF8ToString(key), hex); } catch (e) {}
});

namespace encoder {
void begin(int, int) {}
int read() {
  int n = web::detents;
  web::detents = 0;
  return n;
}
int raw() { return 0; }
}  // namespace encoder

extern "C" {
EMSCRIPTEN_KEEPALIVE void web_turn(int detents) { web::detents += detents; }
EMSCRIPTEN_KEEPALIVE void web_button(int down) {
  if (down) { web::button = true; web::buttonReleased = false; web::buttonSeenAt = 0; }
  else if (web::button) web::buttonReleased = true;
}
EMSCRIPTEN_KEEPALIVE void web_touch(int down, int x, int y) {
  if (down) { if (!web::touching) web::touchSeen = false; web::touching = true; web::touchReleased = false; }
  else if (web::touching) web::touchReleased = true;
  web::touchX = x < 0 ? 0 : x > 239 ? 239 : x;
  web::touchY = y < 0 ? 0 : y > 239 ? 239 : y;
}
EMSCRIPTEN_KEEPALIVE void web_serial(const char *line) {  // same commands as the USB harness
  Serial.input += line;
  Serial.input += '\n';
}
// Re-run setup(): reloads the table and settings from localStorage and returns to the title.
// The demo uses it to swap the visitor's game out before it plays and back in after.
EMSCRIPTEN_KEEPALIVE void web_reboot() {
  web::detents = 0;
  web::button = web::buttonReleased = web::touching = web::touchReleased = false;
  // game::load() keeps the settings in memory when none are saved; a visitor with none gets the defaults.
  game::Settings saved;
  if (web_prefs_get("settings", &saved, sizeof saved) != (int)sizeof saved) {
    game::resetSettings();
    EM_ASM({ try { localStorage.removeItem("lifedial.settings"); } catch (e) {} });  // in memory only, as before
  }
  setup();
}
EMSCRIPTEN_KEEPALIVE void web_warp(float k) { web::clockWarp = k; }
// What the page's adaptive music follows, without going through the serial state line
// (the demo owns that). out[0..5] = players, startLife, alive, started, finished, device music;
// then life[8], dead[8], poison[8].
EMSCRIPTEN_KEEPALIVE void web_table(int *out) {
  const game::Table &t = game::t;
  int head[] = {t.players, t.startLife, game::alive(), t.started, t.finished, game::settings.music};
  for (int i = 0; i < 6; ++i) out[i] = head[i];
  for (int p = 0; p < game::MAXP; ++p) {
    out[6 + p] = t.life[p];
    out[14 + p] = p < t.players && game::dead(p);
    out[22 + p] = t.ctr[game::POISON][p];
  }
}
EMSCRIPTEN_KEEPALIVE uint16_t *web_screen() { return web::screen; }
EMSCRIPTEN_KEEPALIVE int web_brightness() { return web::brightness; }
// Run the 32 kHz sample ISR n times, writing what the speaker pin would do as floats.
EMSCRIPTEN_KEEPALIVE void web_audio(float *out, int n) {
  for (int i = 0; i < n; ++i) {
    if (!web::timerRunning || !webSampleIsr) { out[i] = 0; continue; }
    webSampleIsr(nullptr, nullptr, nullptr);
    out[i] = web::squareOut ? (web::pinHigh ? 1.f : 0.f) : web::sdmLevel / 128.f;
  }
}
}

int main() {
  setup();
  emscripten_set_main_loop(loop, 0, false);
  return 0;
}
