// Rotary encoder decoded in hardware by the ESP32-S3 pulse counter (PCNT).
// Replaces the GPIO-interrupt decoder, which missed edges (and guessed the
// wrong direction) while the audio ISR and display DMA were busy.
#pragma once
#include <stdint.h>

namespace encoder {

void begin(int pinA, int pinB);
// Whole detents turned since the last call (positive = the PCNT's "up"),
// with single quick reversals filtered out as bounce.
int read();
// Raw quadrature count, for debugging.
int raw();

}  // namespace encoder
