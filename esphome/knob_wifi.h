#pragma once
// Wi-Fi power saving, switched from the settings screen at run time, and a
// record of each connection for Home Assistant ("Wi-Fi steps").
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <mutex>
#include "knob_logic.h"
#include "esphome/components/wifi/wifi_component.h"

inline void knob_apply_wifi_saver(bool saver) {
  using namespace esphome::wifi;
  auto mode = saver ? WIFI_POWER_SAVE_LIGHT : WIFI_POWER_SAVE_NONE;
  // Store it so ESPHome reapplies it after a reconnect, then apply it now.
  if (global_wifi_component != nullptr) global_wifi_component->set_power_save_mode(mode);
  esp_wifi_set_ps(saver ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
}

// The address was remembered, not just given by the router (lease_cache).
inline bool knob_address_remembered() {
  esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_dhcp_status_t status;
  return sta != nullptr && esp_netif_dhcpc_get_status(sta, &status) == ESP_OK &&
         status == ESP_NETIF_DHCP_STOPPED;
}
// Connect again and ask the router for an address, which is then the one
// remembered. The old one is too old for the rest of this start.
inline void knob_address_renew() {
#ifdef USE_WIFI_LEASE_CACHE
  ESP_LOGW("knob", "No Home Assistant on the remembered address: asking for a new one");
  esphome::wifi::global_wifi_component->set_lease_cache_max_age(1);
  esp_wifi_disconnect();
#endif
}

// Written by the system's event task, read by the main loop.
static std::mutex knob_wifi_lock;
static knob::WifiLog knob_wifi_log;
static bool knob_wifi_up = false;     // has an address
static bool knob_wifi_ready = false;  // a finished record to publish

inline void knob_wifi_event(void *, esp_event_base_t base, int32_t id, void *data) {
  uint32_t now = (uint32_t) (esp_timer_get_time() / 1000);
  char what[56];
  std::lock_guard<std::mutex> guard(knob_wifi_lock);
  if (base == IP_EVENT) {
    if (id != IP_EVENT_STA_GOT_IP || knob_wifi_up) return;
    knob_wifi_log.add(now, knob_address_remembered() ? "address remembered" : "address");
    knob_wifi_up = knob_wifi_ready = true;
  } else if (id == WIFI_EVENT_SCAN_DONE) {
    // While connected this is only a look for a closer access point.
    if (!knob_wifi_up) knob_wifi_log.add(now, "search done");
  } else if (id == WIFI_EVENT_STA_CONNECTED) {
    auto *e = static_cast<wifi_event_sta_connected_t *>(data);
    snprintf(what, sizeof(what), "joined ..%02X:%02X ch %d", e->bssid[4], e->bssid[5], (int) e->channel);
    if (!knob_wifi_up) knob_wifi_log.add(now, what);
  } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
    auto *e = static_cast<wifi_event_sta_disconnected_t *>(data);
    snprintf(what, sizeof(what), "%s: %s (%d)", knob_wifi_up ? "lost" : "failed",
             knob::wifi_reason(e->reason), (int) e->reason);
    if (knob_wifi_up) knob_wifi_log.begin(now);
    knob_wifi_up = false;
    knob_wifi_log.add(now, what);
  }
}
// Right after ESPHome started Wi-Fi (which makes the event loop).
inline void knob_wifi_record() {
  {
    std::lock_guard<std::mutex> guard(knob_wifi_lock);
    knob_wifi_log.add((uint32_t) (esp_timer_get_time() / 1000), "on");
  }
  esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &knob_wifi_event, nullptr);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &knob_wifi_event, nullptr);
}
// The record of the connection just made, once.
inline bool knob_wifi_take(char (&out)[241]) {
  std::lock_guard<std::mutex> guard(knob_wifi_lock);
  if (!knob_wifi_ready) return false;
  knob_wifi_ready = false;
  memcpy(out, knob_wifi_log.text, sizeof(out));
  return true;
}
