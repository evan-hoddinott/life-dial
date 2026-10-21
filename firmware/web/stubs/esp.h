#pragma once
#include "Arduino.h"
#define DRAM_ATTR
#define IRAM_ATTR
#define log_e(...) ((void)0)
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
#define portENTER_CRITICAL_ISR(m) ((void)(m))
#define portEXIT_CRITICAL_ISR(m) ((void)(m))
#define GPIO_IS_VALID_OUTPUT_GPIO(...) true
using portMUX_TYPE = int;
using esp_err_t = int;
using gpio_num_t = int;
constexpr int ESP_OK = 0, UART_NUM_1 = 1, SERIAL_8N1 = 0, SOC_SDM_CHANNELS_PER_GROUP = 1;
constexpr int SDM_CLK_SRC_DEFAULT = 0, GPTIMER_CLK_SRC_DEFAULT = 0, GPTIMER_COUNT_UP = 0, SIG_GPIO_OUT_IDX = 0;
struct sdm_config_t { int gpio_num, clk_src; uint32_t sample_rate_hz; };
struct gptimer_config_t { int clk_src, direction; uint32_t resolution_hz; int intr_priority; };
struct gptimer_alarm_config_t { uint64_t alarm_count; struct { bool auto_reload_on_alarm; } flags; };
struct gptimer_alarm_event_data_t {};
using gptimer_handle_t = void *;
using sdm_channel_handle_t = void *;
struct gptimer_event_callbacks_t { bool (*on_alarm)(gptimer_handle_t, const gptimer_alarm_event_data_t *, void *); };
inline int SDM;
// GPIO 3 (buzzer) set/clear registers latch the square output for the page.
struct PinSet { void operator=(uint32_t) { web::pinHigh = true; web::squareOut = true; } };
struct PinClear { void operator=(uint32_t) { web::pinHigh = false; web::squareOut = true; } };
inline struct { PinSet out_w1ts; PinClear out_w1tc; struct { int func_sel; } func_out_sel_cfg[64]; } GPIO;
inline struct { struct { int sd_sig; } channels[1]; } sigma_delta_periph_signals;
inline int gptimer_stop(void *) { web::timerRunning = false; return 0; }
inline int gptimer_start(void *) { web::timerRunning = true; return 0; }
inline int gptimer_enable(void *) { return 0; }
inline int gptimer_disable(void *) { return 0; }
inline int gptimer_del_timer(void *) { return 0; }
inline int gptimer_set_raw_count(void *, uint64_t) { return 0; }
inline bool (*webSampleIsr)(gptimer_handle_t, const gptimer_alarm_event_data_t *, void *) = nullptr;
inline int gptimer_register_event_callbacks(void *, gptimer_event_callbacks_t *cb, void *) {
  webSampleIsr = cb->on_alarm;
  return 0;
}
inline int gptimer_set_alarm_action(void *, gptimer_alarm_config_t *) { return 0; }
inline int gptimer_new_timer(gptimer_config_t *, void **p) { *p = reinterpret_cast<void *>(1); return 0; }
inline int sdm_new_channel(sdm_config_t *, void **p) { *p = reinterpret_cast<void *>(1); return 0; }
inline int sdm_channel_set_pulse_density(void *, int v) { web::sdmLevel = (int8_t)v; return 0; }
inline int sdm_channel_disable(void *) { return 0; }
inline int sdm_channel_enable(void *) { return 0; }
inline int sdm_del_channel(void *) { return 0; }
inline void sdm_ll_set_pulse_density(int *, int, int8_t v) { web::sdmLevel = v; web::squareOut = false; }
inline void esp_rom_gpio_connect_out_signal(int, int, bool, bool) {}
inline void gpio_set_level(int, int) {}
inline const char *esp_err_to_name(int) { return "stub"; }
inline int uart_tx_chars(int, const char *, int n) { return n; }  // no Unit Synth in the browser
inline struct {
  void setTxBufferSize(int) {}
  void begin(int, int, int, int) {}
  explicit operator bool() { return true; }
} Serial1;
