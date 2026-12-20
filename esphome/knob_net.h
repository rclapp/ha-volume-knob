#pragma once
// Album art URL: works out which Home Assistant is connected to the knob,
// so album art works without setting ha_url. The URL logic itself is in
// knob_logic.h (knob::art_url), with tests.
#include <array>
#include <cstring>
#include <string>

#include "esphome/components/api/api_server.h"
#include "knob_logic.h"

// The address of the connected Home Assistant, or "" if there isn't one.
inline std::string knob_ha_peer() {
  auto *server = esphome::api::global_api_server;
  if (server == nullptr) return "";
  for (auto &client : server->active_clients()) {
    if (!client || !client->is_authenticated()) continue;
    const char *name = client->get_name();
    if (name == nullptr || std::strstr(name, "Home Assistant") == nullptr) continue;
    std::array<char, esphome::socket::SOCKADDR_STR_LEN> buf{};
    const char *ip = client->get_peername_to(buf);
    if (ip != nullptr && ip[0] != '\0') return ip;
  }
  return "";
}

inline std::string knob_art_url(const std::string &art_path, const char *configured) {
  return knob::art_url(art_path, configured ? configured : "", art_path.empty() ? "" : knob_ha_peer());
}
