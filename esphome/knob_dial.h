#pragma once
// Dial detents, sampled by a 1 ms hardware timer.
//
// The dial sends one short pulse per detent: GPIO 8 clockwise, GPIO 7
// anticlockwise (both idle high, with pull-ups). gpio binary_sensors are
// only read once per main loop, and a screen redraw can hold the loop for
// 60-140 ms, so on a fast turn whole pulses fell between reads and the
// volume rose slower than the dial turned.
//
// Here an esp_timer samples both pins every 1 ms, outside the main loop. A
// pin's level only counts once it has been steady for 2 ms (as the old
// delayed_on_off: 2ms filter did): the pins pick up short spikes from each
// other, and counting those made the volume step back. A detent is counted
// when a pin returns to idle after a steady pulse. knob_dial_take() hands
// the count to the main loop.
//
// Don't use a GPIO interrupt here: installing the ISR service before the
// touch controller does makes ESPHome skip the touch interrupt, and touch
// stops working.
#include <atomic>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "knob_logic.h"

namespace knob_dial {

constexpr int STEADY_MS = 2;

struct Pin {
  gpio_num_t num;
  int idle;      // level at rest
  int state;     // filtered level
  int last_raw;  // previous sample
  int same;      // samples in a row at last_raw
  bool skip;     // started in the middle of a pulse: don't count that one
  std::atomic<int> count;
  uint32_t since = 0;  // when the pulse began, ms
};

inline Pin pins[2] = {{GPIO_NUM_8, 1, 1, 1, 0, false, {0}}, {GPIO_NUM_7, 1, 1, 1, 0, false, {0}}};
inline esp_timer_handle_t timer = nullptr;

// The same clicks for the speaker cards, without doubles (knob::ClickGate),
// and the time between the last two pulses and the last one's length, for the
// log.
inline std::atomic<int> card_count{0};
inline std::atomic<uint32_t> last_gap{0}, last_width{0};
inline knob::ClickGate gate;
inline uint32_t ticks = 0, last_pulse = 0;  // ms, timer only

inline void sample(Pin &p, int dir) {
  int raw = gpio_get_level(p.num);
  if (raw == p.last_raw) {
    if (p.same < STEADY_MS) p.same++;
  } else {
    p.last_raw = raw;
    p.same = 1;
  }
  if (p.same >= STEADY_MS && raw != p.state) {
    p.state = raw;
    if (raw != p.idle) p.since = ticks;
    if (raw == p.idle) {  // a steady pulse just ended
      if (!p.skip) {
        p.count.fetch_add(1);
        last_gap = ticks - last_pulse;
        last_width = ticks - p.since;
        last_pulse = ticks;
        if (gate.pass(ticks)) card_count.fetch_add(dir);
      }
      p.skip = false;
    }
  }
}

inline void on_tick(void *) {
  ticks++;
  sample(pins[0], 1);
  sample(pins[1], -1);
}

}  // namespace knob_dial

inline void knob_dial_setup() {
  if (knob_dial::timer != nullptr) return;
  for (auto &p : knob_dial::pins) {
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << p.num;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    c.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&c);
    // Always idle high. A pin can be low here when a turn of the dial woke
    // the knob; taking that as its rest level would count every detent wrong.
    p.state = p.last_raw = gpio_get_level(p.num);
    p.skip = p.state != p.idle;
  }
  esp_timer_create_args_t args = {};
  args.callback = knob_dial::on_tick;
  args.name = "knob_dial";
  esp_timer_create(&args, &knob_dial::timer);
  esp_timer_start_periodic(knob_dial::timer, 1000);
}

// Detents since the last call: positive clockwise, negative anticlockwise.
inline int knob_dial_take() {
  return knob_dial::pins[0].count.exchange(0) - knob_dial::pins[1].count.exchange(0);
}

// The same for the speaker cards, where one click must never count twice.
inline int knob_dial_take_cards() { return knob_dial::card_count.exchange(0); }
