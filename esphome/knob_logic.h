#pragma once
// Pure logic for the knob firmware: no ESPHome or LVGL calls, so it can be
// unit-tested on a computer (tests/native/test_knob_logic.cpp).
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace knob {

// ---- Touch gestures ------------------------------------------------------

enum Gesture { TAP, SWIPE_LEFT, SWIPE_RIGHT, SWIPE_UP, SWIPE_DOWN, OTHER };

// A move under 40 px both ways is a tap; a swipe must be 40 px or more and
// more than twice as long in its direction as across it.
inline Gesture classify(int dx, int dy) {
  if (std::abs(dx) <= 40 && std::abs(dy) <= 40) return TAP;
  if (std::abs(dx) >= 40 && std::abs(dx) > 2 * std::abs(dy))
    return dx < 0 ? SWIPE_LEFT : SWIPE_RIGHT;
  if (dy <= -40 && std::abs(dy) > 2 * std::abs(dx)) return SWIPE_UP;
  if (dy >= 40 && std::abs(dy) > 2 * std::abs(dx)) return SWIPE_DOWN;
  return OTHER;
}

enum TapZone { ZONE_PREVIOUS, ZONE_NEXT, ZONE_PLAY_PAUSE };

// On the main screen, taps at the left and right edges (in the band beside
// the album art) skip tracks; anywhere else plays or pauses.
inline TapZone main_tap_zone(int x, int y) {
  bool middle_band = y > 90 && y < 240;
  if (middle_band && x < 90) return ZONE_PREVIOUS;
  if (middle_band && x > 270) return ZONE_NEXT;
  return ZONE_PLAY_PAUSE;
}

// Settings rows start at y 58 and repeat every 42 px (38 tall + 4 gap).
constexpr int SETTINGS_ROWS = 6;
inline int settings_row_at(int y) {
  if (y < 56) return -1;
  int r = (y - 56) / 42;
  return r < SETTINGS_ROWS ? r : -1;
}

// Settings → Vibration: one switch per action, kept as bits. Row i of the
// page is bit i. Swipe starts off (a speaker change already shows on screen).
constexpr int VIBE_DIAL = 1, VIBE_PLAY = 2, VIBE_SKIP = 4, VIBE_SWIPE = 8,
              VIBE_HOLD = 16;
constexpr int VIBE_ROWS = 5;  // Dial, Play/pause, Skip track, Swipe, Hold
constexpr int VIBE_DEFAULT = VIBE_DIAL | VIBE_PLAY | VIBE_SKIP | VIBE_HOLD;
inline bool vibe_on(int mask, int action) { return (mask & action) != 0; }
inline int vibe_toggle(int mask, int row) {
  return row >= 0 && row < VIBE_ROWS ? mask ^ (1 << row) : mask;
}

// ---- Playing animation ---------------------------------------------------

// The standing wave under the album art while music plays: WAVE_BARS bars,
// each WAVE_MIN..WAVE_MAX px tall. Two standing-wave modes (the 1st and
// 3rd harmonics, at different speeds) are added, so the shape moves rather
// than only pulsing. t_ms is the time in milliseconds.
constexpr int WAVE_BARS = 7;
constexpr int WAVE_MIN = 3;
constexpr int WAVE_MAX = 20;
inline int wave_height(int bar, uint32_t t_ms) {
  const float pi = 3.14159265f;
  float x = (bar + 0.5f) / WAVE_BARS;  // 0..1 across the bars
  float t = t_ms / 1000.0f;
  float a = std::fabs(std::sin(pi * x) * std::cos(2 * pi * 0.9f * t));
  float b = std::fabs(std::sin(3 * pi * x) * std::cos(2 * pi * 1.7f * t + 1.0f));
  float v = 0.65f * a + 0.35f * b;  // 0..1
  int h = WAVE_MIN + (int) std::lround(v * (WAVE_MAX - WAVE_MIN));
  return h < WAVE_MIN ? WAVE_MIN : (h > WAVE_MAX ? WAVE_MAX : h);
}

// ---- Display settings ------------------------------------------------------

constexpr int DISPLAY_ROWS = 3;  // Clock face, Screen off, Dim at night

// Screen off after: the choices the Display page cycles through.
constexpr int SCREEN_OFF_CHOICES = 6;
constexpr int SCREEN_OFF_DEFAULT = 2;  // 2 min
inline int screen_off_seconds(int i) {
  static const int s[SCREEN_OFF_CHOICES] = {30, 60, 120, 300, 600, 0};
  return (i >= 0 && i < SCREEN_OFF_CHOICES) ? s[i] : s[SCREEN_OFF_DEFAULT];
}
inline const char *screen_off_label(int i) {
  static const char *l[SCREEN_OFF_CHOICES] = {"30 s", "1 min", "2 min", "5 min", "10 min", "Never"};
  return (i >= 0 && i < SCREEN_OFF_CHOICES) ? l[i] : l[SCREEN_OFF_DEFAULT];
}
inline int screen_off_next(int i, int step) {
  int n = (i + step) % SCREEN_OFF_CHOICES;
  return n < 0 ? n + SCREEN_OFF_CHOICES : n;
}

// Dim at night: the backlight's ceiling (0..1) for the sun's elevation in
// degrees. Night is from just after sunset (-3 degrees); no sun reading
// (no Home Assistant yet, or no sun integration) means no dimming.
constexpr float NIGHT_CEILING = 0.35f;
inline float backlight_ceiling(bool dim_at_night, float sun_elevation) {
  if (!dim_at_night || std::isnan(sun_elevation)) return 1.0f;
  return sun_elevation < -3.0f ? NIGHT_CEILING : 1.0f;
}

// ---- Battery ---------------------------------------------------------------

// Percent from the system-rail voltage, by a single-cell LiPo discharge
// curve. Returns -1 for no reading and 101 when USB power is connected
// (the rail reads over about 4.35 V then).
inline int battery_percent(float v) {
  if (std::isnan(v)) return -1;
  if (v > 4.35f) return 101;
  static const float pts[][2] = {{3.30f, 0},   {3.50f, 5},   {3.65f, 15},
                                 {3.75f, 35},  {3.85f, 60},  {4.00f, 85},
                                 {4.20f, 100}};
  if (v <= pts[0][0]) return 0;
  for (int i = 1; i < 7; i++) {
    if (v < pts[i][0]) {
      float f = (v - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
      return (int) (pts[i - 1][1] + f * (pts[i][1] - pts[i - 1][1]));
    }
  }
  return 100;
}

// USB power from one raw rail reading, with a margin so a reading near the
// edge can't flip it back and forth: on over 4.35 V, off under 4.25 V,
// otherwise as before. prev and the result: -1 unknown, 0 off, 1 on.
inline int usb_state(int prev, float v) {
  if (std::isnan(v)) return prev;
  if (v > 4.35f) return 1;
  if (v < 4.25f) return 0;
  return prev < 0 ? 0 : prev;
}

// The battery icon (Font Awesome glyphs in LVGL's built-in fonts) for a
// battery_percent() result: a bolt on USB power, empty when unknown.
inline const char *battery_icon(int pct) {
  if (pct > 100) return "\uF0E7";        // USB power
  if (pct < 0) return "";
  if (pct >= 88) return "\uF240";        // full
  if (pct >= 63) return "\uF241";        // three quarters
  if (pct >= 38) return "\uF242";        // half
  if (pct >= 13) return "\uF243";        // a quarter
  return "\uF244";                       // empty
}

// Under this the main screen's battery meter turns red.
constexpr int BATTERY_LOW = 15;

// ---- Wi-Fi -----------------------------------------------------------------

inline const char *wifi_quality(float rssi) {
  return rssi > -67 ? "Good" : rssi > -75 ? "Fair" : "Weak";
}

// ---- Accent colour ---------------------------------------------------------

inline int wrap_hue(int h) { return ((h % 360) + 360) % 360; }

inline const char *hue_name(int hue) {
  int h = wrap_hue(hue);
  if (h < 15) return "Red";
  if (h < 30) return "Orange";
  if (h < 45) return "Amber";
  if (h < 65) return "Yellow";
  if (h < 95) return "Lime";
  if (h < 145) return "Green";
  if (h < 175) return "Mint";
  if (h < 195) return "Cyan";
  if (h < 220) return "Meter blue";
  if (h < 250) return "Blue";
  if (h < 280) return "Indigo";
  if (h < 310) return "Purple";
  if (h < 335) return "Magenta";
  if (h < 350) return "Pink";
  return "Red";
}

// Hue for a touch at (x, y) on the 360 px round screen: 0 at the top,
// clockwise, the way the ring is drawn.
inline int touch_hue(int x, int y) {
  float a = std::atan2((float) (x - 180), (float) (180 - y)) * 180.0f / (float) M_PI;
  return wrap_hue((int) std::lround(a));
}

inline int touch_radius(int x, int y) {
  return (int) std::sqrt((float) ((x - 180) * (x - 180) + (y - 180) * (y - 180)));
}

// A touch this far from the centre or more is on the colour ring.
constexpr int RING_INNER = 115;

// HSV to 0xRRGGBB; h in degrees, s and v in 0-100.
inline unsigned hsv_to_rgb(int h, int s, int v) {
  float hh = wrap_hue(h) / 60.0f, ss = s / 100.0f, vv = v / 100.0f;
  float c = vv * ss;
  float x = c * (1 - std::fabs(std::fmod(hh, 2.0f) - 1));
  float m = vv - c;
  float r = 0, g = 0, b = 0;
  switch ((int) hh) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
  }
  auto ch = [m](float f) { return (unsigned) std::lround((f + m) * 255); };
  return ch(r) << 16 | ch(g) << 8 | ch(b);
}

// The accent: fixed saturation and brightness, so text stays readable on
// black whatever the hue. Hue 37 is the original amber.
constexpr int ACCENT_SAT = 72, ACCENT_VAL = 100, DEFAULT_HUE = 37;
inline unsigned accent_rgb(int hue) { return hsv_to_rgb(hue, ACCENT_SAT, ACCENT_VAL); }

// ---- Album art -----------------------------------------------------------

// Where to download the album art from. Home Assistant sends a path into
// its media proxy (/api/media_player_proxy/...), or occasionally a full
// URL. The base is the configured ha_url if set; otherwise the address of
// the Home Assistant that's connected to the knob, on port 8123; otherwise
// homeassistant.local. peer is that address as text (IPv4, IPv6, or an
// IPv4-mapped IPv6 address).
inline std::string art_url(const std::string &art_path, const std::string &configured,
                           const std::string &peer) {
  if (art_path.empty()) return "";
  if (art_path.rfind("http://", 0) == 0 || art_path.rfind("https://", 0) == 0) return art_path;
  std::string base;
  if (!configured.empty()) {
    base = configured;
  } else if (!peer.empty()) {
    std::string host = peer;
    if (host.rfind("::ffff:", 0) == 0 && host.find('.') != std::string::npos) host = host.substr(7);
    if (host.find(':') != std::string::npos) host = "[" + host + "]";
    base = "http://" + host + ":8123";
  } else {
    base = "http://homeassistant.local:8123";
  }
  while (!base.empty() && base.back() == '/') base.pop_back();
  return art_path[0] == '/' ? base + art_path : base + "/" + art_path;
}


// Volume while turning. The knob shows the last volume the speaker
// confirmed plus the detents not yet confirmed, so the number follows the
// dial even when a speaker (an Echo, through Amazon's cloud) is slow to
// report back. -1 means no volume is known.
constexpr int VOLUME_STEP_DEFAULT = 2;
// How long to wait for the speaker to confirm a turn before sending the next.
constexpr uint32_t TURN_ACK_MS = 2500;
// How long after the last detent a turn lasts.
constexpr uint32_t TURN_HOLD_MS = 2500;
inline int shown_volume(int confirmed, int steps, int step) {
  if (confirmed < 0) return -1;
  int v = confirmed + steps * step;
  return v < 0 ? 0 : (v > 100 ? 100 : v);
}
// Learns the blueprint's volume per click from a confirmed turn: `before`
// and `after` are volumes in %, `steps` the detents sent. A turn that hit
// 0 or 100 says nothing, so the old value is kept.
inline int learn_step(int before, int after, int steps, int old_step) {
  if (before < 0 || after < 0 || steps == 0 || after == before) return old_step;
  if (after <= 0 || after >= 100) return old_step;
  int d = after - before;
  if ((d > 0) != (steps > 0)) return old_step;
  int a = d < 0 ? -d : d, n = steps < 0 ? -steps : steps;
  int s = (a + n / 2) / n;
  return s < 1 ? old_step : (s > 10 ? 10 : s);
}

}  // namespace knob
