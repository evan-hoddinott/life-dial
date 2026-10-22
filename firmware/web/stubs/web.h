// Shared state between the browser (platform.cpp exports) and the hardware stubs.
#pragma once
#include <stdint.h>

namespace web {
// Inputs from the page. A release is only passed on once the firmware has polled
// the press (button: for 40 ms, past its debounce), so short clicks survive slow frames.
inline bool button = false, buttonReleased = false;
inline uint32_t buttonSeenAt = 0;      // first poll that saw it down, 0 = not yet
inline int detents = 0;                // knob detents not yet read by the firmware
inline bool touching = false, touchReleased = false, touchSeen = false;
inline int touchX = 0, touchY = 0;     // device px, 0..239
inline uint16_t screen[240 * 240];     // byte-swapped RGB565, exactly what the GC9A01 gets
inline int brightness = 255;
// The firmware's clock (millis/micros). warp > 1 runs it faster (the demo skips the tour's dwells).
inline double clockWarp = 1, clockVirt = 0, clockReal = -1;
// Audio: esp.h keeps the firmware's 32 kHz sample ISR; the WebAudio callback runs it on demand.
inline bool timerRunning = false;
inline int8_t sdmLevel = 0;            // sigma-delta (soft sine) output, -128..127
inline bool pinHigh = false;           // square buzzer output
inline bool squareOut = false;         // last ISR wrote the GPIO (square) rather than the SDM
}  // namespace web
