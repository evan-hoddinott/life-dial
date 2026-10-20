#include "encoder.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/pulse_cnt.h>

namespace encoder {

static const int COUNTS_PER_DETENT = 4;  // full quadrature: 4 edges per click
static const int LIMIT = 10000;          // re-zero the hardware counter well before it wraps
static const uint32_t REVERSAL_MS = 60;  // nobody reverses a knob within 60 ms

static pcnt_unit_handle_t unit = nullptr;
static int last = 0, acc = 0, lastDir = 0, total = 0;
static uint32_t lastStepAt = 0;

void begin(int pinA, int pinB) {
  gpio_pullup_en((gpio_num_t)pinA);
  gpio_pullup_en((gpio_num_t)pinB);

  pcnt_unit_config_t unitCfg = {};
  unitCfg.low_limit = -LIMIT - 100;
  unitCfg.high_limit = LIMIT + 100;
  if (pcnt_new_unit(&unitCfg, &unit) != ESP_OK) {
    log_e("encoder: PCNT unit allocation failed");
    unit = nullptr;
    return;
  }
  // Ignore pulses shorter than ~10 us: contact chatter, not rotation.
  pcnt_glitch_filter_config_t filter = {.max_glitch_ns = 10000};
  pcnt_unit_set_glitch_filter(unit, &filter);

  // Standard x4 quadrature: each channel counts its edges, direction from the
  // other channel's level.
  pcnt_chan_config_t a = {};
  a.edge_gpio_num = pinA;
  a.level_gpio_num = pinB;
  pcnt_chan_config_t b = {};
  b.edge_gpio_num = pinB;
  b.level_gpio_num = pinA;
  pcnt_channel_handle_t chA, chB;
  pcnt_new_channel(unit, &a, &chA);
  pcnt_new_channel(unit, &b, &chB);
  pcnt_channel_set_edge_action(chA, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
  pcnt_channel_set_level_action(chA, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  pcnt_channel_set_edge_action(chB, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
  pcnt_channel_set_level_action(chB, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);

  pcnt_unit_enable(unit);
  pcnt_unit_clear_count(unit);
  pcnt_unit_start(unit);
  last = 0;
}

int raw() { return total + last; }

int read() {
  if (!unit) return 0;
  int count = 0;
  pcnt_unit_get_count(unit, &count);
  acc += count - last;
  last = count;
  if (count > LIMIT || count < -LIMIT) {
    pcnt_unit_clear_count(unit);
    total += count;
    last = 0;
  }

  // Snap to whole detents; the remainder stays in acc until the click lands.
  int steps = acc / COUNTS_PER_DETENT;
  if (!steps) return 0;
  acc -= steps * COUNTS_PER_DETENT;

  // A lone click against the direction we were just turning is bounce.
  uint32_t now = millis();
  int dir = steps > 0 ? 1 : -1;
  if (lastDir && dir != lastDir && now - lastStepAt < REVERSAL_MS && abs(steps) == 1) return 0;
  lastDir = dir;
  lastStepAt = now;
  return steps;
}

}  // namespace encoder
