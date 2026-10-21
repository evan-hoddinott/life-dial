// Host integration: real screens, game/history/persistence, tour and indexed renderer.
#include "../../src/main.cpp"
#include <Preferences.h>
#include <cassert>
#include <iostream>

static void frame(uint32_t dt = 20) { hostTime += dt; loop(); }
static void wait(int ms) { for (int n = 0; n < ms; n += 20) frame(); }
static void send(const char *s) { Serial.input = std::string(s) + '\n'; frame(); }
static void readBubble() { wait(1600); assert(tour::typing() == 0); }
static void next(int lesson) { wait(1400); assert(tour::step() == lesson); readBubble(); }
static void tap(ui::Point p) { char s[32]; snprintf(s, sizeof s, "t %d %d", p.x * 2, p.y * 2); send(s); }
static void dump(const char *name) {
  FILE *f = fopen((std::string("/tmp/sol-") + name + ".fb").c_str(), "wb");
  assert(f); fwrite(gfx::fb, 1, sizeof gfx::fb, f); fclose(f);
}
static void skip() { send("B"); assert(!tour::active()); }
int main() {
  setup();
  assert(tour::step() == tour::INTRO);
  assert(game::practicing() && game::t.players == 4);
  frame(); dump("intro");
  int writes = tableWrites;
  int savedSettings = settingsWrites;
  wait(2000); assert(tableWrites == writes && settingsWrites == savedSettings);
  skip();
  assert(game::settings.tipsSeen == tour::TIP_TOUR);
  assert(screen == TITLE);

  // Preserve several undo snapshots, including an open batch and dirty clock.
  game::newTable(6, 25); game::t.started = true;
  game::beginChange(); game::t.life[2] -= 3; game::endBatch();
  game::beginChange(); game::t.life[4] += 7;
  game::Table real = game::t, undo = *game::peekUndo();
  uint32_t batches = game::batchCount();
  game::settings.multStep = 10;
  screen = PLAYER; sel = 4; focus = game::POISON; pickMode = true; pickCursor = 6;
  send("tour");
  assert(tour::step() == 0 && game::settings.multStep == 1);
  savedSettings = settingsWrites;
  game::markDirty(); game::saveSettings(); wait(2000);
  assert(tableWrites == writes && settingsWrites == savedSettings);
  skip();
  assert(!memcmp(&real, &game::t, sizeof real));
  assert(!memcmp(&undo, game::peekUndo(), sizeof undo));
  assert(game::batchCount() == batches && game::batchActive());
  assert(game::settings.multStep == 10);
  assert(screen == PLAYER && sel == 4 && focus == -1 && !pickMode);  // the visit itself starts fresh

  send("tour"); send("b"); assert(tour::step() == tour::PICK);
  // First input completes typing, wrong input never reaches the underlying screen.
  send("B"); assert(!tour::typing() && screen == OVERVIEW);
  send("b"); assert(screen == OVERVIEW && tour::step() == tour::PICK);
  send("+1"); assert(sel == 2); next(tour::OPEN);
  dump("open");
  send("b"); assert(screen == PLAYER); next(tour::LIFE);
  dump("life");
  int life = game::t.life[sel]; send("b"); assert(screen == PLAYER);
  send("-1"); assert(game::t.life[sel] == life - 1);
  readBubble(); send("b"); assert(screen == OVERVIEW); next(tour::UNDO);
  wait(10000);  // rewind cannot time out or disappear
  tap({60,31}); assert(game::t.life[sel] == life); next(tour::MULT);
  dump("mult");
  tap(ui::handPos(4)); assert(game::settings.multStep == 5); next(tour::SWORD);
  tap(ui::handPos(1)); assert(screen == CMDR_AMOUNT); readBubble();
  send("+1"); assert(cmdAmount == 6); readBubble();
  send("b"); assert(screen == CMDR_SOURCE); readBubble();
  dump("source");
  int src = cmdSrc; send("+1"); assert(cmdSrc != src && cmdSrc != sel); readBubble();
  send("b"); wait(1000); assert(game::t.cmd[sel][cmdSrc] == 6); next(tour::HEART);
  assert(screen == PLAYER);
  tap(ui::handPos(0, true)); assert(burn); readBubble();
  send("+1"); assert(burnAmount == 1); readBubble();
  int own = game::t.life[sel]; send("b"); assert(!burn && game::t.life[sel] == own);
  for (int p = 0; p < 4; ++p) if (p != sel) assert(game::t.life[p] == 39);
  next(tour::MENU); send("B"); assert(screen == TMENU); next(tour::READY);
  dump("ready"); send("b"); assert(!tour::active());
  assert(!memcmp(&real, &game::t, sizeof real));
  assert(!memcmp(&undo, game::peekUndo(), sizeof undo));
  assert(game::settings.tipsSeen == 15 && !game::settings.seenControls);

  // Leave/stay works during done and restores the selected lesson.
  send("tour"); send("b"); readBubble(); send("+1");
  tap({60,15}); assert(tour::leaving()); readBubble(); dump("leave");
  send("b"); assert(!tour::leaving()); next(tour::OPEN);
  tap({60,15}); readBubble(); send("B"); assert(!tour::active());
  assert(!memcmp(&real, &game::t, sizeof real));

  // Settings replay returns to settings; reset clears the first-boot bit.
  screen = SETTINGS; sSel = S_CONTROLS; send("b"); assert(tour::active()); skip();
  assert(screen == SETTINGS && sSel == S_CONTROLS);
  game::resetSettings(); assert(game::settings.tipsSeen == 0 && !game::settings.music);
  // A tour opened during an in-flight shot lands it on the real table first.
  screen = CMDR_SOURCE; sel = 2; cmdSrc = 1; cmdAmount = 3; dealCommander();
  shotStage = SH_FLIGHT;
  game::Table beforeShot = game::t;
  send("tour"); skip();
  assert(shotStage == SH_NONE);
  assert(game::t.life[2] == beforeShot.life[2] - 3);
  assert(game::t.cmd[2][1] == beforeShot.cmd[2][1] + 3);

  // Animation time may cross UINT32_MAX and can briefly precede a timestamp.
  hostTime = UINT32_MAX - 100; frameWallAt = hostTime; gfx::setTime(hostTime);
  send("tour"); send("b");
  int remaining = tour::typing(); gfx::setTime(nowMs() - 25); tour::update(tourView());
  assert(tour::typing() == remaining);
  frame(); readBubble(); assert(tour::demo() == 1); // initial TURN demo
  send("B"); assert(tour::demo() == 0 && screen == OVERVIEW); // wrong input stops immediately
  wait(2800); assert(tour::demo() == 0);
  wait(300); assert(tour::demo() == 1); // idle replay
  tap({60,15}); readBubble(); send("B"); assert(!tour::active());
  send("s"); assert(Serial.output.find("tour=-1") != std::string::npos);
  std::cout << "tour integration passed\n";
}
