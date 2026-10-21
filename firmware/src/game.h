// Table state for 2..8 players, batched undo history, and flash persistence.
#pragma once
#include <stdint.h>

namespace game {

constexpr int MAXP = 8;
enum Counter : uint8_t { POISON, ENERGY, EXPERIENCE, RAD, NCOUNTERS };
enum DayNight : uint8_t { DN_OFF, DN_DAY, DN_NIGHT };
enum Hints : uint8_t { HINTS_AUTO, HINTS_ON, HINTS_OFF };

struct Table {
  uint8_t version;
  uint8_t players;
  int16_t startLife;
  int16_t life[MAXP];
  uint8_t ctr[NCOUNTERS][MAXP];
  uint8_t cmd[MAXP][MAXP];  // cmd[victim][source]
  int8_t monarch, initiative;
  uint8_t blessing;         // bitmask by seat
  uint8_t dayNight;
  int8_t turn, starter;
  uint16_t round;
  bool started;             // false until the setup flow finishes
  uint32_t biggestHit;
  int8_t biggestVictim;
  uint32_t dealt[MAXP], healed[MAXP];
  uint32_t elapsedSeconds;
  bool finished;
};

struct Settings {
  uint8_t version;
  bool music;
  uint8_t volume;  // 0..3
  bool scanlines;
  uint8_t multStep;  // editing step selected by the PLAYER hand: 1, 5 or 10
  uint8_t brightness;  // 0..3
  bool knobReverse;
  uint8_t output;    // audio::Output
  bool seenControls;
  uint8_t tipsSeen;  // overview, player, commander source tutorials
  uint8_t hints;     // Hints
};
void resetSettings();

extern Table t;
extern Settings settings;

void newTable(uint8_t players, int16_t startLife);
bool dead(int p);
int alive();
int nextAlive(int from);  // next living seat clockwise after `from`

// Call before any change: starts a new undo batch if the last change was
// more than BATCH_MS ago. Returns true when a new batch began.
constexpr uint32_t BATCH_MS = 1500;
bool beginChange();
bool batchActive();
void endBatch();  // close the current batch so the next change is its own undo step
uint32_t lastChange();
uint32_t batchCount();  // bumps whenever a new undo batch starts
bool undo();
const Table *peekUndo();  // snapshot that the next undo will restore
void markDirty();         // persist setup changes without adding undo history
void clearHistory();

void beginPractice();
void endPractice();
bool practicing();

void load();
void saveSettings();
void update();  // commits settled batches and periodically saves elapsed time
void finish();  // stop the run clock after accounting for the final seconds

}  // namespace game
