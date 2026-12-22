#pragma once
// Power: a slower processor while the screen is off, and the pins held
// through deep sleep. The rules for when to sleep are in knob_logic.h.
#include <driver/gpio.h>
#include <esp_attr.h>
#include <esp_pm.h>
#include <esp_sleep.h>
#include <sdkconfig.h>
#if CONFIG_ULP_COPROC_TYPE_FSM
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#include <ulp.h>
#include <ulp_adc.h>
#include "esphome/components/adc/adc_sensor.h"
#endif

// Kept through deep sleep (RTC memory): the knob went to sleep because the
// battery was empty, so a wake checks for USB power or a recovered battery
// before it stays up.
static RTC_DATA_ATTR bool knob_empty_sleep = false;
// This start was the empty-battery timer, not a touch: keep the screen
// dark while the knob checks the battery.
static bool knob_dark_start = false;

// Woken by USB power (knob_watch_usb). If it ever wakes with no USB there,
// the watch is off until USB is really seen, so it can't drain the battery.
static bool knob_usb_wake = false;
static RTC_DATA_ATTR bool knob_usb_watch_bad = false;

#if CONFIG_ULP_COPROC_TYPE_FSM
// ESPHome's battery sensor holds the ADC, and has no way to let go of it.
using KnobAdcHandles = adc_oneshot_unit_handle_t (*)[2];
KnobAdcHandles knob_adc_handles();
template<KnobAdcHandles P> struct KnobAdcReach {
  friend KnobAdcHandles knob_adc_handles() { return P; }
};
template struct KnobAdcReach<&esphome::adc::ADCSensor::shared_adc_handles>;

// Just before deep sleep: the chip's small helper processor reads the
// battery pin every 2 s and wakes the knob when the voltage says USB. The
// pin sees half the rail: 2.2 V is 4.4 V, over any battery.
inline void knob_watch_usb() {
  if (knob_usb_watch_bad) return;
  adc_oneshot_unit_handle_t &held = (*knob_adc_handles())[0];
  if (held != nullptr) {
    adc_oneshot_del_unit(held);
    held = nullptr;
  }
  ulp_adc_cfg_t adc = {};
  adc.adc_n = ADC_UNIT_1;
  adc.channel = ADC_CHANNEL_0;
  adc.atten = ADC_ATTEN_DB_12;
  adc.width = ADC_BITWIDTH_DEFAULT;
  adc.ulp_mode = ADC_ULP_MODE_FSM;
  if (ulp_adc_init(&adc) != ESP_OK) return;
  adc_cali_curve_fitting_config_t fit = {};
  fit.unit_id = ADC_UNIT_1;
  fit.chan = ADC_CHANNEL_0;
  fit.atten = ADC_ATTEN_DB_12;
  fit.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_cali_handle_t cali = nullptr;
  if (adc_cali_create_scheme_curve_fitting(&fit, &cali) != ESP_OK) return;
  int limit = 0, mv = 0;
  while (limit < 4095 && adc_cali_raw_to_voltage(cali, limit, &mv) == ESP_OK && mv < 2200) limit++;
  adc_cali_delete_scheme_curve_fitting(cali);
  if (limit < 1000 || limit >= 4095) return;
  const ulp_insn_t program[] = {
      I_MOVI(R2, 0),                         // average of four readings
      I_ADC(R1, 0, 0), I_ADDR(R2, R2, R1),
      I_ADC(R1, 0, 0), I_ADDR(R2, R2, R1),
      I_ADC(R1, 0, 0), I_ADDR(R2, R2, R1),
      I_ADC(R1, 0, 0), I_ADDR(R2, R2, R1),
      I_RSHI(R0, R2, 2),
      M_BL(1, (uint16_t) limit),             // battery: sleep on
      I_WAKE(),
      M_LABEL(1),
      I_HALT(),
  };
  size_t size = sizeof(program) / sizeof(ulp_insn_t);
  if (ulp_process_macros_and_load(0, program, &size) != ESP_OK) return;
  ulp_set_wakeup_period(0, 2000000);
  // The ADC's settings are lost in sleep unless this part stays powered.
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  if (esp_sleep_enable_ulp_wakeup() == ESP_OK && ulp_run(0) == ESP_OK)
    ESP_LOGI("power", "USB power wakes the knob (reading over %d)", limit);
  delay(20);
}
#else
inline void knob_watch_usb() {}
#endif

// Backlight (47) off; display reset (21) low, the panel's lowest-power
// state; touch reset (10) high, so the touch chip stays on and its
// interrupt (9) can wake the knob.
static constexpr gpio_num_t KNOB_PIN_BACKLIGHT = GPIO_NUM_47;
static constexpr gpio_num_t KNOB_PIN_LCD_RESET = GPIO_NUM_21;
static constexpr gpio_num_t KNOB_PIN_TOUCH_RESET = GPIO_NUM_10;

inline void knob_drive_pin(gpio_num_t pin, int level) {
  gpio_config_t c = {};
  c.pin_bit_mask = 1ULL << pin;
  c.mode = GPIO_MODE_OUTPUT;
  c.pull_up_en = GPIO_PULLUP_DISABLE;
  c.pull_down_en = GPIO_PULLDOWN_DISABLE;
  c.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&c);
  gpio_set_level(pin, level);
}

// Just before deep sleep.
inline void knob_hold_pins_for_sleep() {
  knob_drive_pin(KNOB_PIN_BACKLIGHT, 0);
  knob_drive_pin(KNOB_PIN_LCD_RESET, 0);
  knob_drive_pin(KNOB_PIN_TOUCH_RESET, 1);
  gpio_hold_en(KNOB_PIN_BACKLIGHT);
  gpio_hold_en(KNOB_PIN_LCD_RESET);
  gpio_hold_en(KNOB_PIN_TOUCH_RESET);
  gpio_deep_sleep_hold_en();
}

// First thing at start, before the display and touch are set up. After the
// empty-battery timer the backlight stays held off (dark start).
inline void knob_release_pins_at_start() {
#if CONFIG_ULP_COPROC_TYPE_FSM
  ulp_timer_stop();
#endif
  knob_usb_wake = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_ULP;
  knob_dark_start = knob_empty_sleep &&
                    esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(KNOB_PIN_LCD_RESET);
  gpio_hold_dis(KNOB_PIN_TOUCH_RESET);
  if (!knob_dark_start) gpio_hold_dis(KNOB_PIN_BACKLIGHT);
}

// The backlight may light again (after a dark start).
inline void knob_release_backlight() {
  knob_dark_start = false;
  gpio_hold_dis(KNOB_PIN_BACKLIGHT);
}

// The wake pins (dial 7 and 8, touch interrupt 9) all idle high. Sleeping
// with one low would wake the knob straight away.
inline bool knob_wake_pins_idle() {
  return gpio_get_level(GPIO_NUM_7) && gpio_get_level(GPIO_NUM_8) && gpio_get_level(GPIO_NUM_9);
}

// Processor speed: full while the screen is on, down to 80 MHz when idle
// while it is off. Needs CONFIG_PM_ENABLE; a no-op without it.
inline void knob_cpu_rest(bool rest) {
#if CONFIG_PM_ENABLE
  esp_pm_config_t c = {};
  c.max_freq_mhz = 240;
  c.min_freq_mhz = rest ? 80 : 240;
  c.light_sleep_enable = false;
  esp_pm_configure(&c);
#endif
}
