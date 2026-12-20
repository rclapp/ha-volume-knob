#pragma once
// Dial detents, counted in a GPIO interrupt.
//
// The dial sends one short pulse per detent: GPIO 8 clockwise, GPIO 7
// anticlockwise. A gpio binary_sensor is only read once per main loop, and
// a screen redraw can hold the loop for 60-140 ms, so on a fast turn whole
// pulses fell between reads and the volume rose slower than the dial
// turned. Here every pulse is counted as it happens; knob_dial_take() hands
// the count to the main loop.
//
// The idle level of each pin is read at start, so a pulse is a change away
// from it, whichever way the board wires it. Edges within 2 ms of a counted
// one are contact bounce and ignored.
#include <atomic>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_timer.h"

namespace knob_dial {

struct Pin {
  gpio_num_t num;
  int idle;
  int level;
  int64_t last_us;
  std::atomic<int> count;
};

inline Pin pins[2] = {{GPIO_NUM_8, 0, 0, 0, {0}}, {GPIO_NUM_7, 0, 0, 0, {0}}};

inline void on_edge(void *arg) {
  Pin *p = static_cast<Pin *>(arg);
  int lvl = gpio_get_level(p->num);
  if (lvl == p->level) return;
  p->level = lvl;
  if (lvl == p->idle) return;
  int64_t now = esp_timer_get_time();
  if (now - p->last_us < 2000) return;
  p->last_us = now;
  p->count.fetch_add(1);
}

}  // namespace knob_dial

inline void knob_dial_setup() {
  gpio_install_isr_service(0);  // already installed is fine
  for (auto &p : knob_dial::pins) {
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << p.num;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    c.intr_type = GPIO_INTR_ANYEDGE;
    gpio_config(&c);
    p.idle = gpio_get_level(p.num);
    p.level = p.idle;
    gpio_isr_handler_add(p.num, knob_dial::on_edge, &p);
  }
}

// Detents since the last call: positive clockwise, negative anticlockwise.
inline int knob_dial_take() {
  return knob_dial::pins[0].count.exchange(0) - knob_dial::pins[1].count.exchange(0);
}
