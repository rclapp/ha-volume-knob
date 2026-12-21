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

namespace knob_dial {

constexpr int STEADY_MS = 2;

struct Pin {
  gpio_num_t num;
  int idle;      // level at rest
  int state;     // filtered level
  int last_raw;  // previous sample
  int same;      // samples in a row at last_raw
  std::atomic<int> count;
};

inline Pin pins[2] = {{GPIO_NUM_8, 1, 1, 1, 0, {0}}, {GPIO_NUM_7, 1, 1, 1, 0, {0}}};
inline esp_timer_handle_t timer = nullptr;

inline void sample(Pin &p) {
  int raw = gpio_get_level(p.num);
  if (raw == p.last_raw) {
    if (p.same < STEADY_MS) p.same++;
  } else {
    p.last_raw = raw;
    p.same = 1;
  }
  if (p.same >= STEADY_MS && raw != p.state) {
    p.state = raw;
    if (raw == p.idle) p.count.fetch_add(1);  // a steady pulse just ended
  }
}

inline void on_tick(void *) {
  sample(pins[0]);
  sample(pins[1]);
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
    p.idle = p.state = p.last_raw = gpio_get_level(p.num);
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
