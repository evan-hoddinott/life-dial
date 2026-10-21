// Host integration: real screens, game/history/persistence, tour and indexed renderer.
#include "../../src/main.cpp"
#include <Preferences.h>
#include <cassert>
#include <iostream>

static void frame(uint32_t dt = 20) { hostTime += dt; loop(); }
static void wait(int ms) { for (int n = 0; n < ms; n += 20) frame(); }
static void send(const char *s) { Serial.input = std::string(s) + '\n'; frame(); }
static void readBubble() {
  for (int n = 0; n < 6000 && tour::typing(); n += 20) frame();
  assert(tour::typing() == 0); wait(400);
}
static void next(int lesson) { wait(1400); assert(tour::step() == lesson); readBubble(); }
static void tap(ui::Point p) { char s[32]; snprintf(s, sizeof s, "t %d %d", p.x * 2, p.y * 2); send(s); }
static void dump(const char *name) {
  FILE *f = fopen((std::string("/tmp/sol-") + name + ".fb").c_str(), "wb");
  assert(f); fwrite(gfx::fb, 1, sizeof gfx::fb, f); fclose(f);
}
// Walks the first act (the dial's own inputs) to Sol's card.
static void toCard() {
  assert(tour::step() == tour::BASIC_PRESS);
  send("b"); wait(2000); send("+6"); wait(2000); tap({60, 35}); wait(2000); send("B"); wait(2000);
  assert(tour::step() == tour::INTRO && !tour::typing());
}
static void skip() { toCard(); send("B"); assert(!tour::active()); }
static void swallowed(Input in, bool sameDrawing = false) {
  uint8_t before[N * N];
  if (sameDrawing) { memset(gfx::fb, 0, sizeof gfx::fb); tour::draw(); memcpy(before, gfx::fb, sizeof before); }
  tour::filter(in, tourView());
  assert(!in.turn && !in.press && !in.hold && !in.tap);
  if (sameDrawing) {
    memset(gfx::fb, 0, sizeof gfx::fb); tour::draw();
    assert(!memcmp(before, gfx::fb, sizeof before)); // swallowed inputs never show NOPE
  }
}
static void quietInputs() {
  swallowed(Input{.turn = 1}, true);
  swallowed(Input{.press = true}, true);
  swallowed(Input{.hold = true}, true);
  swallowed(Input{.tap = true, .tx = 4, .ty = 60}, true);
}
static void lookMask(int lesson, int beat) {
  memset(gfx::fb, gfx::CREAM, sizeof gfx::fb); tour::draw();
  for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
    bool lit = (lesson == tour::TABLE ? beat != 0 : beat != 1) &&
        x >= 31 && x <= 88 && y >= (lesson == tour::TABLE ? 24 : 5) && y <= (lesson == tour::TABLE ? 76 : 61);
    if (lesson == tour::TABLE ? beat != 1 : beat != 0)
      for (int i = 0; i < (lesson == tour::TABLE ? 4 : 7); ++i) {
        ui::Point p = lesson == tour::TABLE ? ui::seatPos(i,4) : ui::handPos(i,false);
        int dx = x - p.x, dy = y - p.y, r = lesson == tour::TABLE ? 13 : 9;
        lit |= dx * dx + dy * dy <= r * r;
      }
    if (lit) assert(gfx::fb[y * N + x] == gfx::CREAM); // no dimming or dashes inside the union
  }
  assert(gfx::fb[0] != gfx::CREAM);
}
static void look(int lesson, int after, Screen home) {
  assert(tour::step() == lesson && screen == home);
  for (int beat = 0; beat < 3; ++beat) {
    assert(tour::phase() == beat && !tour::celebrating());
    readBubble();
    char name[16]; snprintf(name, sizeof name, "%s_%d", lesson == tour::TABLE ? "table" : "seat", beat); dump(name);
    send("+1"); send("B"); tap({4, 60});
    assert(tour::phase() == beat && tour::step() == lesson && screen == home);
    int seat = sel, life = game::t.life[sel];
    send("b");
    assert(screen == home && sel == seat && game::t.life[sel] == life && !tour::celebrating());
    if (beat < 2) lookMask(lesson, beat + 1); // before the next bubble appears
  }
  assert(tour::step() == after && tour::phase() == 0);
}
static void toPick() { toCard(); send("b"); look(tour::TABLE, tour::PICK, OVERVIEW); }
static void realPlayer(uint8_t hints) {
  assert(!tour::active());
  game::newTable(4, 40);
  clearTourFx(); sel = 1; focus = -1;
  game::settings.tipsSeen = 15;
  game::settings.hints = hints;
  game::settings.multStep = 1;
  go(PLAYER); tipDismissed = true;
}
static void coached(int lesson) {
  assert(tour::active() && tour::coaching() && !game::practicing());
  assert(tour::step() == lesson && tour::phase() == 1 && tour::pipCount() == 1);
}
static void leaveCoach(uint8_t bit) {
  readBubble();
  tap({60, bit == tour::TIP_MULT ? 15 : 105}); assert(tour::leaving());
  readBubble(); send("B");
  assert(!tour::active() && !game::practicing() && (game::settings.tipsSeen & bit));
}
static void firstUse() {
  assert(tour::TIP_CMDR == 16 && tour::TIP_HEART == 32 && tour::TIP_MULT == 64);
  for (uint8_t hints : {game::HINTS_AUTO, game::HINTS_ON}) {
    // MULT already changed before the explanation. Neither LOOK press edits life.
    realPlayer(hints);
    game::Table before = game::t;
    uint32_t batches = game::batchCount();
    tap(ui::handPos(4)); coached(tour::MULT);
    assert(game::settings.multStep == 5);
    readBubble(); dump("coach_mult"); send("b"); assert(tour::phase() == 2 && screen == PLAYER);
    readBubble(); send("b"); assert(tour::celebrating()); wait(1400);
    assert(!tour::active() && screen == PLAYER && game::settings.tipsSeen == (15 | tour::TIP_MULT));
    assert(!memcmp(&before, &game::t, sizeof before) && game::batchCount() == batches);
    tap(ui::handPos(4)); assert(!tour::active() && game::settings.multStep == 10);

    // Commander coaching starts after PICK opens the real amount screen.
    realPlayer(hints); lastCmdAmount = 1;
    send("B"); assert(pickMode && pickCursor == 1);
    send("b"); coached(tour::CMDR); assert(screen == CMDR_AMOUNT);
    batches = game::batchCount();
    readBubble(); send("+2"); assert(cmdAmount == 3 && tour::phase() == 2);
    readBubble(); send("b"); assert(screen == CMDR_SOURCE && tour::phase() == 3);
    readBubble(); int source = cmdSrc; send("+1");
    assert(cmdSrc != source && cmdSrc != sel && tour::phase() == 4); source = cmdSrc;
    readBubble(); send("b"); wait(1400);
    assert(game::t.life[1] == 37 && game::t.cmd[1][source] == 3 && tour::phase() == 5);
    readBubble(); dump("coach_rule"); send("b"); assert(tour::celebrating()); wait(1400);
    assert(!tour::active() && screen == OVERVIEW && game::settings.tipsSeen == (15 | tour::TIP_CMDR));
    assert(game::batchCount() == batches + 1 && !game::batchActive());
    assert(game::peekUndo()->life[1] == 40 && game::peekUndo()->cmd[1][source] == 0);
    assert(game::undo() && game::t.life[1] == 40 && game::t.cmd[1][source] == 0);
    go(PLAYER); tipDismissed = true;
    tap(ui::handPos(1)); assert(!tour::active() && screen == CMDR_AMOUNT);

    // The heart burns every opponent, preserves its owner, and creates one undo step.
    realPlayer(hints); batches = game::batchCount();
    tap(ui::handPos(0, true)); coached(tour::HEART); assert(burn && !pickMode);
    readBubble(); send("+2"); assert(burnAmount == 2 && tour::phase() == 2);
    readBubble(); send("b"); assert(!burn && screen == OVERVIEW);
    assert(game::t.life[1] == 40);
    for (int p = 0; p < 4; ++p) if (p != 1) assert(game::t.life[p] == 38);
    wait(1400);
    assert(!tour::active() && screen == OVERVIEW && game::settings.tipsSeen == (15 | tour::TIP_HEART));
    assert(game::batchCount() == batches + 1 && !game::batchActive());
    assert(game::undo()); for (int p = 0; p < 4; ++p) assert(game::t.life[p] == 40);
    go(PLAYER); tipDismissed = true;
    tap(ui::handPos(0, true)); assert(burn && !tour::active());
  }

  // Real commander chapters retain table size, selected seat, source and remembered amount.
  for (int players : {2, 8}) {
    realPlayer(game::HINTS_AUTO);
    game::newTable(players, 100);
    sel = players == 2 ? 1 : 6;
    lastCmdAmount = players == 2 ? 1 : 12;
    lastAttacker = players == 2 ? 0 : 5;
    int expected = lastCmdAmount + 1;
    tap(ui::handPos(1)); coached(tour::CMDR);
    assert(cmdAmount == expected - 1 && cmdSrc == lastAttacker && game::t.players == players);
    readBubble(); send("+1"); assert(cmdAmount == expected);
    readBubble(); send("b"); readBubble(); send("+1");
    int source = players == 2 ? 0 : 7;
    assert(tour::phase() == 4 && cmdSrc == source && sel == (players == 2 ? 1 : 6));
    readBubble(); send("b"); wait(1400);
    assert(tour::phase() == 5 && game::t.cmd[sel][source] == expected);
    for (int p = 0; p < players; ++p) assert(game::t.life[p] == (p == sel ? 100 - expected : 100));
    readBubble(); send("b"); wait(1400);
    assert(!tour::active() && !game::practicing() && game::settings.tipsSeen == (15 | tour::TIP_CMDR));
    assert(game::undo() && game::t.life[sel] == 100 && game::t.cmd[sel][source] == 0);
  }

  // OFF suppresses every first-use chapter without blocking the requested action.
  realPlayer(game::HINTS_OFF);
  tap(ui::handPos(4)); assert(!tour::active() && game::settings.multStep == 5);
  tap(ui::handPos(1)); assert(!tour::active() && screen == CMDR_AMOUNT);
  go(PLAYER); focus = -1;
  tap(ui::handPos(0, true)); assert(!tour::active() && burn);
  send("+1"); assert(burnAmount == 5); send("b");
  for (int p = 0; p < 4; ++p) assert(game::t.life[p] == (p == 1 ? 40 : 35));
  assert(game::settings.tipsSeen == 15);

  // Leaving marks only this chapter and resumes the real action where it was.
  realPlayer(game::HINTS_AUTO);
  tap(ui::handPos(4)); coached(tour::MULT); leaveCoach(tour::TIP_MULT);
  assert(screen == PLAYER && game::settings.multStep == 5 && game::settings.tipsSeen == (15 | tour::TIP_MULT));
  tap(ui::handPos(4)); assert(!tour::active() && game::settings.multStep == 10);
  realPlayer(game::HINTS_AUTO);
  tap(ui::handPos(0, true)); coached(tour::HEART);
  readBubble(); send("+1"); leaveCoach(tour::TIP_HEART);
  assert(screen == PLAYER && burn && burnAmount == 1);
  send("b"); assert(screen == OVERVIEW && game::t.life[0] == 39 && game::t.life[1] == 40);
  realPlayer(game::HINTS_AUTO); lastCmdAmount = 1;
  tap(ui::handPos(1)); coached(tour::CMDR);
  // The amount spotlight puts Sol in the lower cap.
  readBubble(); tap({60, 105}); assert(tour::leaving());
  readBubble(); send("B");
  assert(!tour::active() && screen == CMDR_AMOUNT && game::settings.tipsSeen == (15 | tour::TIP_CMDR));
  send("+1"); assert(cmdAmount == 2);
}
int main() {
  setup();
  assert(tour::step() == tour::BASIC_PRESS && tour::pipCount() == 5);
  assert(game::practicing() && game::t.players == 4);
  // First act: black first, then the dial; the taught input counts even mid-typing, others don't.
  frame(); for (int i = 0; i < N * N; ++i) assert(!gfx::fb[i]);
  wait(1300); assert(tour::typing() > 0); dump("basic_press");
  send("+1"); tap({60, 35}); assert(tour::step() == tour::BASIC_PRESS && !tour::celebrating());
  send("b"); assert(tour::celebrating()); dump("basic_press_done");
  wait(1000); send("b"); wait(1000); assert(tour::step() == tour::BASIC_TURN);  // presses while done are dropped
  readBubble(); dump("basic_turn");
  send("+2"); send("-1"); assert(tour::step() == tour::BASIC_TURN && !tour::celebrating());
  dump("basic_turn_progress");
  send("b"); send("-3"); assert(tour::celebrating()); wait(2000);
  assert(tour::step() == tour::BASIC_TAP); readBubble(); dump("basic_tap");
  tap({100, 100}); assert(!tour::celebrating());
  tap({64, 38}); assert(tour::celebrating()); wait(2000);
  assert(tour::step() == tour::BASIC_HOLD); readBubble(); dump("basic_hold");
  send("b"); assert(!tour::celebrating()); readBubble(); dump("basic_hold_longer");
  send("B"); assert(tour::celebrating()); dump("basic_hold_done"); wait(2000);
  assert(tour::step() == tour::INTRO && !tour::typing());
  assert(game::t.life[0] == 40 && screen == OVERVIEW);  // nothing leaked to the table
  frame(); dump("intro");
  int writes = tableWrites;
  int savedSettings = settingsWrites;
  wait(2000); assert(tableWrites == writes && settingsWrites == savedSettings);
  send("B"); assert(!tour::active());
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
  assert(tour::step() == tour::BASIC_PRESS && game::settings.multStep == 1);
  savedSettings = settingsWrites;
  game::markDirty(); game::saveSettings(); wait(2000);
  assert(tableWrites == writes && settingsWrites == savedSettings);
  skip();
  assert(!memcmp(&real, &game::t, sizeof real));
  assert(!memcmp(&undo, game::peekUndo(), sizeof undo));
  assert(game::batchCount() == batches && game::batchActive());
  assert(game::settings.multStep == 10);
  assert(screen == PLAYER && sel == 4 && focus == -1 && !pickMode);  // the visit itself starts fresh

  send("tour"); toCard(); send("b"); assert(tour::step() == tour::TABLE);
  lookMask(tour::TABLE, 0);
  // The opening beat waits, then types at 35 ms with an extra pause after punctuation.
  int text = tour::typing();
  wait(280); assert(tour::typing() == text);
  frame(); assert(tour::typing() == text);
  frame(); assert(tour::typing() == text - 1);
  for (int n = 0; n < 2000 && tour::typing() > text - 23; n += 20) frame();
  assert(tour::typing() == text - 23); // EACH CHIP IS / ONE PLAYER.
  int atPeriod = tour::typing();
  wait(200); assert(tour::typing() == atPeriod);
  wait(40); assert(tour::typing() < atPeriod);
  look(tour::TABLE, tour::PICK, OVERVIEW);
  // Nothing reveals words before their bubble shows up.
  swallowed(Input{.press = true}); assert(tour::typing() > 0); wait(300);
  // TURN/HOLD leave typing alone. PRESS/TAP reveal, then all inputs wait 400 ms.
  int remaining = tour::typing();
  swallowed(Input{.turn = 1}, true); swallowed(Input{.hold = true}, true);
  assert(tour::typing() == remaining && screen == OVERVIEW && sel == 1);
  swallowed(Input{.press = true}); assert(!tour::typing()); quietInputs();
  wait(380); quietInputs(); assert(tour::step() == tour::PICK && sel == 1);
  frame();
  send("+1"); assert(sel == 2 && tour::celebrating());
  quietInputs(); wait(400); dump("tap_card");
  send("b"); send("B"); send("+1"); tap({4,60});
  assert(tour::step() == tour::PICK && tour::celebrating() && screen == OVERVIEW && sel == 2);
  wait(800); assert(tour::step() == tour::PICK && tour::celebrating());
  wait(40); assert(tour::step() == tour::OPEN && screen == OVERVIEW);
  wait(300); swallowed(Input{.tap = true, .tx = 4, .ty = 60});
  assert(!tour::typing() && screen == OVERVIEW); quietInputs(); wait(400);
  dump("open");
  send("b"); assert(screen == PLAYER); next(tour::SEAT);
  look(tour::SEAT, tour::LIFE, PLAYER); readBubble();
  dump("life");
  int life = game::t.life[sel]; send("b"); assert(screen == PLAYER);
  send("-1"); assert(game::t.life[sel] == life - 1);
  readBubble(); send("b"); assert(screen == OVERVIEW); next(tour::UNDO);
  wait(10000);  // rewind cannot time out or disappear
  tap({60,31}); assert(game::t.life[sel] == life); next(tour::MENU);
  // A screen change at stage zero rebuilds the lesson as a player-owned trip home.
  screen = PLAYER; frame(); assert(tour::typing()); readBubble();
  send("B"); assert(screen == PLAYER && tour::step() == tour::MENU);
  send("b"); assert(screen == OVERVIEW && tour::typing()); readBubble();
  send("B"); assert(screen == TMENU); next(tour::READY);
  assert(screen == TMENU && game::t.started);
  for (int p = 0; p < 4; ++p) assert(game::t.life[p] == 40);
  send("b"); assert(screen == TMENU && tour::active());
  send("B"); assert(screen == OVERVIEW && tour::step() == tour::READY && tour::typing()); readBubble();
  dump("ready"); send("b"); assert(!tour::active());
  assert(!memcmp(&real, &game::t, sizeof real));
  assert(!memcmp(&undo, game::peekUndo(), sizeof undo));
  assert(game::settings.tipsSeen == 15 && !game::settings.seenControls);

  // Leave/stay works during done and restores the selected lesson.
  send("tour"); toPick(); readBubble(); send("+1");
  tap({60,15}); assert(tour::leaving());
  swallowed(Input{.press = true}); assert(!tour::typing()); quietInputs();
  wait(380); quietInputs(); assert(tour::active() && tour::leaving()); frame(); dump("leave");
  send("b"); assert(!tour::leaving()); next(tour::OPEN);
  tap({60,15}); readBubble(); send("B"); assert(!tour::active());
  assert(!memcmp(&real, &game::t, sizeof real));

  // Help offers chapters and the controls reference, even with hints disabled.
  game::settings.hints = game::HINTS_OFF;
  screen = SETTINGS; sSel = S_CONTROLS; send("b");
  assert(screen == HELP && !tour::active()); dump("help");
  hSel = H_CONTROLS; send("b"); assert(screen == CONTROLS);
  send("b"); assert(screen == HELP && game::settings.seenControls);
  hSel = H_FULL; send("b"); assert(tour::active()); skip();
  assert(screen == HELP && hSel == H_FULL);

  // One practice chapter restores the live table, multiplier and undo history.
  real = game::t; undo = *game::peekUndo(); batches = game::batchCount();
  uint8_t seen = game::settings.tipsSeen;
  int realMult = game::settings.multStep;
  hSel = H_MULT; send("b");
  assert(game::practicing() && !tour::coaching() && tour::step() == tour::MULT);
  assert(tour::pipCount() == 1 && screen == OVERVIEW);
  readBubble(); send("b"); assert(screen == PLAYER);
  readBubble(); tap(ui::handPos(4));
  assert(game::settings.multStep == 5 && tour::phase() == 1);
  readBubble(); send("b"); assert(tour::phase() == 2);
  readBubble(); send("b"); assert(tour::celebrating()); wait(1400);
  assert(!tour::active() && !game::practicing() && screen == HELP && hSel == H_MULT);
  assert(!memcmp(&real, &game::t, sizeof real));
  assert(!memcmp(&undo, game::peekUndo(), sizeof undo));
  assert(game::batchCount() == batches && game::settings.multStep == realMult);
  assert(game::settings.tipsSeen == seen); // replay never consumes a first-use hint
  hSel = H_BACK; send("b"); assert(screen == SETTINGS);

  game::resetSettings(); assert(game::settings.tipsSeen == 0 && !game::settings.music);
  // A tour opened during an in-flight shot lands it on the real table first.
  screen = CMDR_SOURCE; sel = 2; cmdSrc = 1; cmdAmount = 3; dealCommander();
  shotStage = SH_FLIGHT;
  game::Table beforeShot = game::t;
  send("tour"); skip();
  assert(shotStage == SH_NONE);
  assert(game::t.life[2] == beforeShot.life[2] - 3);
  assert(game::t.cmd[2][1] == beforeShot.cmd[2][1] + 3);

  firstUse();

  // Animation time may cross UINT32_MAX and can briefly precede a timestamp.
  hostTime = UINT32_MAX - 100; frameWallAt = hostTime; gfx::setTime(hostTime);
  send("tour"); toPick();
  remaining = tour::typing(); gfx::setTime(nowMs() - 25); tour::update(tourView());
  assert(tour::typing() == remaining);
  frame(); readBubble(); assert(tour::demo() == 1); // initial TURN demo
  send("B"); assert(tour::demo() == 0 && screen == OVERVIEW); // wrong input stops immediately
  wait(5700); assert(tour::demo() == 0);
  wait(300); assert(tour::demo() == 1); // idle replay
  tap({60,15}); readBubble(); send("B"); assert(!tour::active());
  send("s"); assert(Serial.output.find("tour=-1") != std::string::npos);
  std::cout << "tour integration passed\n";
}
