#pragma once
// Touch and vibration, on their own task.
//
// ESPHome reads the touch chip once per main loop, and a screen redraw or a
// cover download can hold that loop for 60-170 ms. A quick tap came and went
// in between, and a quick swipe was first seen halfway and taken for a tap.
//
// Here the touch interrupt wakes a small task that reads the chip every
// 10 ms while a finger is down, and queues each touch and lift with its
// time. The main loop takes them from the queue (read_touch), so a busy
// screen can delay a touch but not lose it. The task also runs the vibration
// motor, so a tap is felt when the finger lifts, however busy the screen is.
//
// After knob_touch_begin() only this task uses the I2C bus. ESPHome's cst816
// component still resets and sets up the chip; its interrupt is replaced.
#include <atomic>
#include <cstdint>

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <esp_attr.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "esphome/core/hal.h"
#include "knob_logic.h"

namespace knob_finger {

struct Event {
  bool down;    // a touch, or a lift
  bool felt;    // the task already played the tap's vibration
  int16_t x, y;
  uint32_t ms;  // on the same clock as millis()
};

constexpr gpio_num_t INT_PIN = GPIO_NUM_9;
constexpr uint32_t TOUCH_BIT = 1, BUZZ_BIT = 2;

inline QueueHandle_t events = nullptr;
inline TaskHandle_t task = nullptr;
inline i2c_master_dev_handle_t touch_dev = nullptr, motor_dev = nullptr;
// Where the finger is now.
inline std::atomic<int> x{0}, y{0};
// The vibration to play next, and those a tap on the screen as it is now
// would play (knob::buzz_code; 0 none).
inline std::atomic<uint32_t> buzz{0}, tap_play{0}, tap_skip{0};

// The main loop's own clock: another one can be a few ms ahead of it, and a
// touch from the "future" would count as held for ages.
inline uint32_t now_ms() { return esphome::millis(); }

static void IRAM_ATTR on_interrupt(void *) {
  BaseType_t woken = pdFALSE;
  xTaskNotifyFromISR(task, TOUCH_BIT, eSetBits, &woken);
  portYIELD_FROM_ISR(woken);
}

inline void motor_write(uint8_t reg, uint8_t value) {
  uint8_t b[2] = {reg, value};
  i2c_master_transmit(motor_dev, b, 2, 20);
}

// DRV2605: set up the motor mode, then play one library effect.
// LRA open loop gives a clear click on this knob's motor, scaled by the
// clamp voltage; ERM gives a lighter tick.
inline void play(uint32_t code) {
  if (motor_dev == nullptr) return;
  if (code == knob::BUZZ_STANDBY) {
    motor_write(0x01, 0x40);
    return;
  }
  const uint8_t effect = code & 0xFF, clamp = (code >> 16) & 0xFF;
  const bool lra = code & knob::BUZZ_LRA, twice = code & knob::BUZZ_TWICE;
  motor_write(0x01, 0x00);  // out of standby
  if (lra) {
    motor_write(0x1A, 0xB6);   // N_ERM_LRA = LRA
    motor_write(0x1D, 0x81);   // LRA open loop
    motor_write(0x16, 0x53);   // rated 1.8 V rms
    motor_write(0x17, clamp);  // 21 mV a step; 0x89 is 2.9 V
    motor_write(0x03, 0x06);   // LRA library
  } else {
    motor_write(0x1A, 0x36);  // N_ERM_LRA = ERM
    motor_write(0x1D, 0xA0);
    motor_write(0x16, 0x8D);  // rated 3.0 V
    motor_write(0x17, 0x9B);  // clamp 3.3 V
    motor_write(0x03, 0x01);  // ERM library A
  }
  // Twice: the effect, an 80 ms pause, the effect again.
  motor_write(0x04, effect);
  motor_write(0x05, twice ? 0x80 | 8 : 0x00);
  motor_write(0x06, twice ? effect : 0x00);
  motor_write(0x07, 0x00);
  motor_write(0x0C, 0x01);  // go
}

// 1 a finger (px, py set), 0 none, -1 the chip didn't answer.
inline int read_finger(int &px, int &py) {
  uint8_t reg = 0x02, d[5];
  if (i2c_master_transmit_receive(touch_dev, &reg, 1, d, sizeof(d), 20) != ESP_OK) return -1;
  int fingers = d[0] & 0x0F;
  int rx = (d[1] & 0x0F) << 8 | d[2], ry = (d[3] & 0x0F) << 8 | d[4];
  if (fingers < 1 || fingers > 2 || rx == 0xFFF || ry == 0xFFF) return 0;
  px = rx > 359 ? 359 : rx;
  py = ry > 359 ? 359 : ry;
  return 1;
}

inline void run(void *) {
  bool down = false;
  int looks = 0;   // reads left to find the finger an interrupt announced
  int misses = 0;  // reads in a row without one while it is down
  int x0 = 0, y0 = 0;
  uint32_t down_ms = 0, feel_play = 0, feel_skip = 0;
  for (;;) {
    uint32_t bits = 0;
    xTaskNotifyWait(0, UINT32_MAX, &bits, down || looks > 0 ? pdMS_TO_TICKS(10) : portMAX_DELAY);
    if (bits & BUZZ_BIT) {
      uint32_t b = buzz.exchange(0);
      if (b != 0) play(b);
    }
    if ((bits & TOUCH_BIT) && !down) looks = 4;
    if (!down && looks == 0) continue;
    int px = 0, py = 0;
    int got = read_finger(px, py);
    if (got == 1) {
      misses = 0;
      x = px;
      y = py;
      if (down) continue;
      down = true;
      looks = 0;
      x0 = px;
      y0 = py;
      down_ms = now_ms();
      feel_play = tap_play;
      feel_skip = tap_skip;
      Event e{true, false, (int16_t) px, (int16_t) py, down_ms};
      xQueueSend(events, &e, 0);
      continue;
    }
    if (!down) {
      looks--;
      continue;
    }
    // One empty read can be a glitch in the middle of a swipe.
    if (++misses < (got == 0 ? 2 : 5)) continue;
    down = false;
    misses = 0;
    Event e{false, false, (int16_t) x.load(), (int16_t) y.load(), now_ms()};
    if (e.ms - down_ms < 600 && knob::main_gesture(y0, e.x - x0, e.y - y0) == knob::TAP) {
      auto zone = knob::main_tap_zone(x0, y0);
      bool skip = zone == knob::ZONE_PREVIOUS || zone == knob::ZONE_NEXT;
      uint32_t feel = skip ? feel_skip : feel_play;
      if (feel != 0) {
        play(feel);
        e.felt = true;
      }
    }
    xQueueSend(events, &e, 0);
  }
}

// Scrolling and tapping the Favorites list is LVGL's own. It looks at the
// finger now and then, so a touch that came and went is still shown to it
// once.
inline bool lv_down = false, lv_unseen = false;
inline void lv_read(lv_indev_t *, lv_indev_data_t *data) {
  data->point.x = x;
  data->point.y = y;
  data->state = lv_down || lv_unseen ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  lv_unseen = false;
}

}  // namespace knob_finger

// Once the touch chip is set up. Returns false if the bus isn't there.
inline bool knob_touch_begin() {
  using namespace knob_finger;
  if (task != nullptr) return true;
  i2c_master_bus_handle_t bus = nullptr;
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
  i2c_device_config_t c = {};
  c.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  c.scl_speed_hz = 400000;
  c.device_address = 0x15;
  if (i2c_master_bus_add_device(bus, &c, &touch_dev) != ESP_OK) return false;
  c.device_address = 0x5A;
  if (i2c_master_bus_add_device(bus, &c, &motor_dev) != ESP_OK) motor_dev = nullptr;
  events = xQueueCreate(16, sizeof(Event));
  if (events == nullptr ||
      xTaskCreate(run, "knob_touch", 4096, nullptr, 5, &task) != pdPASS) {
    task = nullptr;
    return false;
  }
  gpio_isr_handler_add(INT_PIN, on_interrupt, nullptr);
  lv_indev_t *in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, lv_read);
  return true;
}

inline bool knob_touch_next(knob_finger::Event &e) {
  return knob_finger::events != nullptr && xQueueReceive(knob_finger::events, &e, 0) == pdTRUE;
}

// Play a vibration (knob::buzz_code). A new one replaces one still waiting.
inline void knob_buzz(uint32_t code) {
  if (code == 0 || knob_finger::task == nullptr) return;
  knob_finger::buzz = code;
  xTaskNotify(knob_finger::task, knob_finger::BUZZ_BIT, eSetBits);
}
