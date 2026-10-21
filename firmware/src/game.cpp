#include "game.h"
#include "audio.h"

#include <Arduino.h>
#include <Preferences.h>
#include <stddef.h>

namespace game {

static const uint8_t TABLE_VERSION = 2, SETTINGS_VERSION = 4;
static const int HIST = 24;

Table t;
static const Settings DEFAULT_SETTINGS = {SETTINGS_VERSION, false /*music*/, 2, true, 1, 2, false, audio::OUT_BUZZER, false, 0, HINTS_AUTO};
Settings settings = DEFAULT_SETTINGS;

static Table hist[HIST];
static int histN = 0;
static uint32_t lastChangeAt = 0, batches = 0;
static bool dirty = false, batchOpen = false, clockDirty = false;
static uint32_t clockAt = 0, clockRemainder = 0, savedAt = 0;
static Preferences prefs;
static bool practice = false;
static struct {
  Table table, history[HIST];
  Settings settings;
  int count;
  uint32_t changeAt, batches, clockAt, remainder, savedAt, at;
  bool dirty, open, clockDirty;
} real;

bool practicing() { return practice; }
void beginPractice() {
  if (practice) return;
  memcpy(&real.table, &t, sizeof t);
  memcpy(real.history, hist, sizeof hist);
  real.settings = settings;
  real.count = histN;
  real.changeAt = lastChangeAt; real.batches = batches;
  real.clockAt = clockAt; real.remainder = clockRemainder; real.savedAt = savedAt;
  real.dirty = dirty; real.open = batchOpen; real.clockDirty = clockDirty;
  real.at = millis();
  practice = true;
  newTable(4, 40);
  t.started = true;
  settings.multStep = 1;
}
void endPractice() {
  if (!practice) return;
  uint32_t dt = millis() - real.at;
  memcpy(&t, &real.table, sizeof t);
  memcpy(hist, real.history, sizeof hist);
  settings = real.settings;
  histN = real.count;
  lastChangeAt = real.open || real.changeAt ? real.changeAt + dt : 0; batches = real.batches;
  clockAt = real.clockAt + dt; clockRemainder = real.remainder; savedAt = real.savedAt + dt;
  dirty = real.dirty; batchOpen = real.open; clockDirty = real.clockDirty;
  practice = false;
}

void newTable(uint8_t players, int16_t startLife) {
  memset(&t, 0, sizeof t);
  t.version = TABLE_VERSION;
  t.players = players;
  t.startLife = startLife;
  for (int p = 0; p < MAXP; ++p) t.life[p] = startLife;
  t.monarch = t.initiative = -1;
  t.round = 1;
  t.biggestVictim = -1;
  clockAt = millis();
  clockRemainder = 0;
  clearHistory();
  dirty = true;
}

bool dead(int p) {
  if (t.life[p] <= 0 || t.ctr[POISON][p] >= 10) return true;
  for (int s = 0; s < MAXP; ++s)
    if (t.cmd[p][s] >= 21) return true;
  return false;
}

int alive() {
  int n = 0;
  for (int p = 0; p < t.players; ++p) n += !dead(p);
  return n;
}

int nextAlive(int from) {
  for (int i = 1; i <= t.players; ++i) {
    int p = (from + i) % t.players;
    if (!dead(p)) return p;
  }
  return from;
}

static void commitBatch() {
  if (!batchOpen) return;
  const Table &before = hist[histN - 1];
  for (int p = 0; p < t.players; ++p) {
    // Net change over the batch, so an overshoot that gets dialled back is not a hit or a heal.
    int d = t.life[p] - before.life[p];
    if (d < 0 && (uint32_t)-d > t.biggestHit) {
      t.biggestHit = -d;
      t.biggestVictim = p;
    }
    if (d > 0) t.healed[p] += d;
    for (int v = 0; v < t.players; ++v) {
      int hit = t.cmd[v][p] - before.cmd[v][p];
      if (hit > 0) t.dealt[p] += hit;
    }
  }
  batchOpen = false;
}

bool beginChange() {
  uint32_t now = millis();
  bool fresh = !batchOpen || now - lastChangeAt > BATCH_MS;
  if (fresh) {
    commitBatch();
    if (histN == HIST) {
      memmove(hist, hist + 1, sizeof(Table) * (HIST - 1));
      histN = HIST - 1;
    }
    hist[histN++] = t;
    batchOpen = true;
    ++batches;
  }
  lastChangeAt = now;
  dirty = true;
  return fresh;
}

bool batchActive() { return batchOpen && millis() - lastChangeAt <= BATCH_MS; }
uint32_t lastChange() { return lastChangeAt; }
uint32_t batchCount() { return batches; }
void endBatch() { commitBatch(); lastChangeAt = 0; }

bool undo() {
  if (!histN) return false;
  uint32_t elapsed = t.elapsedSeconds;
  t = hist[--histN];
  t.elapsedSeconds = elapsed;
  batchOpen = false;
  lastChangeAt = 0;
  dirty = true;
  return true;
}

const Table *peekUndo() { return histN ? &hist[histN - 1] : nullptr; }
void markDirty() { dirty = true; }

void clearHistory() {
  histN = 0;
  batchOpen = false;
  lastChangeAt = 0;
}

void load() {
  prefs.begin("lifedial", false);
  Settings s;
  if (prefs.getBytes("settings", &s, sizeof s) == sizeof s && s.version == SETTINGS_VERSION) settings = s;
  Table saved = {};
  size_t size = prefs.getBytes("table", &saved, sizeof saved);
  // Version 1 ended at started and had 2-byte struct alignment. Keep those games.
  constexpr size_t LEGACY_SIZE = (offsetof(Table, started) + sizeof(bool) + 1) & ~size_t(1);
  bool legacy = size == LEGACY_SIZE && saved.version == 1;
  if ((legacy || (size == sizeof saved && saved.version == TABLE_VERSION)) &&
      saved.players >= 2 && saved.players <= MAXP) {
    t = saved;
    if (legacy) {
      t.version = TABLE_VERSION;
      t.biggestVictim = -1;
    }
  } else newTable(4, 40);
  clearHistory();
  clockAt = savedAt = millis();
  clockRemainder = 0;
  clockDirty = false;
  dirty = legacy;
}

void resetSettings() {
  settings = DEFAULT_SETTINGS;
  saveSettings();
}

void saveSettings() { if (!practice) prefs.putBytes("settings", &settings, sizeof settings); }

static void updateClock() {
  uint32_t now = millis(), dt = now - clockAt;
  clockAt = now;
  if (!t.started || t.finished) return;
  clockRemainder += dt;
  if (clockRemainder >= 1000) {
    t.elapsedSeconds += clockRemainder / 1000;
    clockRemainder %= 1000;
    clockDirty = true;
  }
}

void finish() {
  updateClock();
  endBatch();
  t.finished = true;
  dirty = true;
}

void update() {
  if (practice) return;
  updateClock();
  if (batchOpen && !batchActive()) endBatch();
  // The clock alone only reaches flash every few minutes: each NVS write stalls the frame.
  if (!batchOpen && (dirty || (clockDirty && millis() - savedAt >= 180000))) {
    prefs.putBytes("table", &t, sizeof t);
    savedAt = millis();
    dirty = clockDirty = false;
  }
}

}  // namespace game
