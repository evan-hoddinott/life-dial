#include "game.h"
#include "audio.h"

#include <Arduino.h>
#include <Preferences.h>

namespace game {

static const uint8_t TABLE_VERSION = 1, SETTINGS_VERSION = 3;
static const int HIST = 24;

Table t;
static const Settings DEFAULT_SETTINGS = {SETTINGS_VERSION, false /*music*/, 2, true, 5, 2, false, audio::OUT_BUZZER, false, 0, HINTS_AUTO};
Settings settings = DEFAULT_SETTINGS;

static Table hist[HIST];
static int histN = 0;
static uint32_t lastChangeAt = 0;
static bool dirty = false;
static Preferences prefs;

void newTable(uint8_t players, int16_t startLife) {
  memset(&t, 0, sizeof t);
  t.version = TABLE_VERSION;
  t.players = players;
  t.startLife = startLife;
  for (int p = 0; p < MAXP; ++p) t.life[p] = startLife;
  t.monarch = t.initiative = -1;
  t.round = 1;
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

bool beginChange() {
  uint32_t now = millis();
  bool fresh = lastChangeAt == 0 || now - lastChangeAt > BATCH_MS;
  if (fresh) {
    if (histN == HIST) {
      memmove(hist, hist + 1, sizeof(Table) * (HIST - 1));
      histN = HIST - 1;
    }
    hist[histN++] = t;
  }
  lastChangeAt = now;
  dirty = true;
  return fresh;
}

bool batchActive() { return lastChangeAt && millis() - lastChangeAt <= BATCH_MS; }
uint32_t lastChange() { return lastChangeAt; }
void endBatch() { lastChangeAt = 0; }

bool undo() {
  if (!histN) return false;
  t = hist[--histN];
  lastChangeAt = 0;
  dirty = true;
  return true;
}

const Table *peekUndo() { return histN ? &hist[histN - 1] : nullptr; }
void markDirty() { dirty = true; }

void clearHistory() {
  histN = 0;
  lastChangeAt = 0;
}

void load() {
  prefs.begin("lifedial", false);
  Settings s;
  if (prefs.getBytes("settings", &s, sizeof s) == sizeof s && s.version == SETTINGS_VERSION) settings = s;
  Table saved;
  if (prefs.getBytes("table", &saved, sizeof saved) == sizeof saved && saved.version == TABLE_VERSION &&
      saved.players >= 2 && saved.players <= MAXP)
    t = saved;
  else
    newTable(4, 40);
  dirty = false;
}

void resetSettings() {
  settings = DEFAULT_SETTINGS;
  saveSettings();
}

void saveSettings() { prefs.putBytes("settings", &settings, sizeof settings); }

void update() {
  if (dirty && !batchActive()) {
    prefs.putBytes("table", &t, sizeof t);
    dirty = false;
  }
}

}  // namespace game
