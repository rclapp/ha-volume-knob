#pragma once
// Wi-Fi power saving, switched from the settings screen at run time.
#include <esp_wifi.h>
#include "esphome/components/wifi/wifi_component.h"

inline void knob_apply_wifi_saver(bool saver) {
  using namespace esphome::wifi;
  auto mode = saver ? WIFI_POWER_SAVE_LIGHT : WIFI_POWER_SAVE_NONE;
  // Store it so ESPHome reapplies it after a reconnect, then apply it now.
  if (global_wifi_component != nullptr) global_wifi_component->set_power_save_mode(mode);
  esp_wifi_set_ps(saver ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
}
