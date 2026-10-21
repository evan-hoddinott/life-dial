// Small native-pixel controls shared by the v2 screens.
#pragma once
#include <stdint.h>

namespace ui {
struct Point { int x, y; };
void init();
Point seatPos(int seat, int count);
Point mapSeatPos(int seat, int count);
int mapSeatHit(int x, int y, int count);
Point offsetSeat(int seat, int count, float distance);
Point arcPoint(int source, int victim, int count, float progress);
void line(Point a, Point b, uint8_t color, int width = 1);
void arrowhead(Point tip, Point from, uint8_t color);
void commanderArc(int source, int victim, int count, uint32_t phase);
void cracks(Point p, int radius, int severity);
void sticker(int id, int y, bool white, int fade);
void summaryCard(int card, int seat, uint32_t value, uint32_t since);
Point menuPos(int item, int count);
Point handPos(int item, bool focused = false);
int seatHit(int x, int y, int count);
int menuHit(int x, int y, int count);
int handHit(int x, int y, int focus);
void touch(int x, int y, uint32_t now);
void ripple(uint32_t now);
void chip(Point p, int r, const uint8_t *ramp, bool gold = false, bool flat = false);
void chipIcon(Point p, int r, int id, bool gold, const uint8_t *remap,
              uint32_t movedAt, uint32_t idleAt, int phase, bool flat = false, bool bright = false);
void menuIcon(int id, const uint8_t *remap = nullptr);
void multChip(Point p, int step, bool gold, bool bright, uint32_t movedAt);
void pill(const char *label, int cy, uint8_t fill, uint8_t shade, int width = 0, bool flat = false);
bool pillHit(int x, int y, int cy, const char *label, int width = 0);
void hint(const char *key, const char *word, int y, int x = -1);
void tooltip(const char *const *keys, const char *const *words, int rows);
void chevrons(int value, int y, int maxWidth = 76);
void number(int value, int y, const uint8_t *remap = nullptr, int maxWidth = 76);
void arrowLine(const char *before, const char *after, int y,
               const uint8_t *beforeRemap, const uint8_t *afterRemap);
}  // namespace ui
