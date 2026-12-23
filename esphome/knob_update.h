#pragma once
// Firmware updates: the stable or the beta channel, and installing on
// request. A build without the updater ("extra secure", docs/SECURITY.md)
// still compiles; these then do nothing.
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#ifdef USE_UPDATE
#include "esphome/components/http_request/update/http_request_update.h"

inline esphome::http_request::HttpRequestUpdate *knob_updater() {
  // The only update entity the knob has.
  for (auto *u : esphome::App.get_updates())
    return static_cast<esphome::http_request::HttpRequestUpdate *>(u);
  return nullptr;
}
static bool knob_update_beta = false;
inline void knob_update_channel(bool beta) {
  knob_update_beta = beta;
  if (auto *u = knob_updater())
    u->set_source_url(beta ? "https://rclapp.github.io/ha-volume-knob/firmware/beta/volume-knob.manifest.json"
                           : "https://rclapp.github.io/ha-volume-knob/firmware/volume-knob.manifest.json");
}
inline void knob_update_check() {
  if (auto *u = knob_updater()) u->update();
}
// Installs the version the channel offers, also an older one: Home
// Assistant hides an update that isn't newer, so this is the way back from
// beta to stable. False when there is nothing to install.
inline bool knob_update_install() {
  auto *u = knob_updater();
  if (u == nullptr || u->state != esphome::update::UPDATE_STATE_AVAILABLE) return false;
  // Just switched to stable, and its answer isn't here yet.
  if (!knob_update_beta && u->update_info.latest_version.find('-') != std::string::npos) return false;
  u->perform(false);
  return true;
}
inline bool knob_updating() {
  auto *u = knob_updater();
  return u != nullptr && u->state == esphome::update::UPDATE_STATE_INSTALLING;
}
#else
inline bool knob_updating() { return false; }
inline void knob_update_channel(bool) {}
inline void knob_update_check() {}
inline bool knob_update_install() { return false; }
#endif
