#pragma once
// Pure logic for the knob firmware: no ESPHome or LVGL calls, so it can be
// unit-tested on a computer (tests/native/test_knob_logic.cpp).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

// The same on the main screen, where the speaker's name at the top invites a
// swipe but the round glass is narrow and a finger follows its curve. A touch
// that starts up there counts as a swipe after 18 px, in whichever direction
// it mostly went, instead of as a tap (which would play or pause).
constexpr int TOP_BAND = 100, TOP_SWIPE = 18;
inline Gesture main_gesture(int y0, int dx, int dy) {
  if (y0 >= TOP_BAND) return classify(dx, dy);
  int ax = std::abs(dx), ay = std::abs(dy);
  if (ax < TOP_SWIPE && ay < TOP_SWIPE) return TAP;
  if (ax >= ay) return dx < 0 ? SWIPE_LEFT : SWIPE_RIGHT;
  return dy < 0 ? SWIPE_UP : SWIPE_DOWN;
}

enum TapZone { ZONE_PREVIOUS, ZONE_NEXT, ZONE_PLAY_PAUSE, ZONE_SPEAKER, ZONE_SONG };
// The speaker's name and dots. It reaches a little into the album art (from
// y 74): fingers land low, and a miss there would pause the music.
constexpr int SPEAKER_BAND = 100;

// On the main screen, taps at the left and right edges (in the band beside
// the album art) skip tracks, a tap on the speaker's name opens the speaker
// cards, and anywhere else plays or pauses.
inline TapZone main_tap_zone(int x, int y) {
  if (y < SPEAKER_BAND) return ZONE_SPEAKER;
  bool middle_band = y > 90 && y < 240;
  if (middle_band && x < 90) return ZONE_PREVIOUS;
  if (middle_band && x > 270) return ZONE_NEXT;
  // The progress bar under the album art, and the song below it.
  if (y >= 244 && y < 304 && x > 60 && x < 300) return ZONE_SONG;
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

// How strong the vibrations are: Settings → Vibration → Strength.
constexpr int STRENGTHS = 3, STRENGTH_DEFAULT = 2;
inline const char *strength_label(int s) {
  return s == 0 ? "Light" : s == 2 ? "Strong" : "Medium";
}
// One vibration as a number: the DRV2605 effect, the motor mode, played
// twice, and the drive voltage (LRA only). 0 is none.
constexpr uint32_t BUZZ_LRA = 1u << 8, BUZZ_TWICE = 1u << 9, BUZZ_STANDBY = 1u << 31;
constexpr uint32_t buzz_code(bool lra, int effect, bool twice, int clamp = 0x89) {
  return (uint32_t) (effect & 0xFF) | (lra ? BUZZ_LRA : 0) | (twice ? BUZZ_TWICE : 0) |
         (uint32_t) (clamp & 0xFF) << 16;
}
// The vibration for an action (VIBE_*), at up to 0x89 (2.9 V). ERM effect 1
// is a light tick. LRA effects 7, 8 and 9 are a soft bump, a rounded thump
// rather than a click, at 100, 60 and 30%; 14 is a full-strength buzz. Strong
// is for a knob on a table, felt through the glass by one fingertip.
inline uint32_t vibe_code(int action, int strength) {
  const uint32_t tick = buzz_code(false, 1, false);
  const uint32_t thump = buzz_code(true, strength == 2 ? 7 : 8, false);
  if (action == VIBE_DIAL) return strength == 2 ? buzz_code(true, 9, false) : tick;
  if (action == VIBE_HOLD)
    return strength == 0 ? buzz_code(true, 6, false) : buzz_code(true, strength == 1 ? 7 : 14, false);
  uint32_t tap = strength == 0 ? tick : thump;
  return action == VIBE_SKIP ? tap | BUZZ_TWICE : tap;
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

constexpr int DISPLAY_ROWS = 5;  // Clock face, Screen off, Dim at night, Knob sleeps, Power saver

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

// Percent from the system-rail voltage, by this battery's discharge
// curve. Returns -1 for no reading and 101 when USB power is connected
// (the rail reads over about 4.35 V then).
inline int battery_percent(float v) {
  if (std::isnan(v)) return -1;
  if (v > 4.35f) return 101;
  // Measured on a knob in use, from a full charge to the empty cutoff in
  // equal steps of time. Under load a full battery reads about 4.0 V.
  static const float pts[][2] = {{3.40f, 0},   {3.61f, 16},  {3.725f, 32},
                                 {3.785f, 47}, {3.855f, 63}, {3.93f, 79},
                                 {4.00f, 100}};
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

// The battery meter: averages the last 6 readings (30 s), and starts over
// when USB power comes or goes, so charger and battery readings never mix.
// Settled once 4 readings in a row agree to 0.08 V, or after 12 readings
// (a minute) whatever they are; until then the percentage is unknown.
struct BatteryMeter {
  float buf[6] = {};
  int count = 0, usb = -1;
  bool settled = false;
  float add(float v, int usb_now) {
    if (std::isnan(v)) return average();
    if (usb_now != usb) {
      usb = usb_now;
      count = 0;
      settled = false;
    }
    buf[count % 6] = v;
    count++;
    if (!settled && count >= 4) {
      float lo = v, hi = v;
      for (int k = 1; k <= 4; k++) {
        float r = buf[(count - k) % 6];
        if (r < lo) lo = r;
        if (r > hi) hi = r;
      }
      if (hi - lo <= 0.08f || count >= 12) settled = true;
    }
    if (count > 6000) count -= 5988;  // stays a multiple of 6 apart
    return average();
  }
  float average() const {
    if (count == 0) return NAN;
    int n = count < 6 ? count : 6;
    float sum = 0;
    for (int k = 0; k < n; k++) sum += buf[k];
    return sum / n;
  }
  // As battery_percent(): 101 on USB power, -1 unknown.
  int percent() const {
    if (usb == 1) return 101;
    if (usb < 0 || !settled) return -1;
    int p = battery_percent(average());
    return p > 100 ? 100 : p;
  }
};
inline BatteryMeter battery_meter;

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

// Favorites: the highlighted row is centred at y 176 and rows are about
// 46 px apart. A tap within 34 px of the centre means the highlighted row.
constexpr int FAV_CENTER_Y = 176, FAV_TAP_SLOP = 34;
inline int favorite_row(int touch_y, int highlighted, int tapped) {
  int d = touch_y - FAV_CENTER_Y;
  return d >= -FAV_TAP_SLOP && d <= FAV_TAP_SLOP ? highlighted : tapped;
}
// Row i of the names as Home Assistant sent them, "a|b|c".
inline std::string favorite_name(const std::string &names, int i) {
  if (i < 0) return "";
  size_t start = 0;
  while (i-- > 0) {
    start = names.find('|', start);
    if (start == std::string::npos) return "";
    start++;
  }
  size_t end = names.find('|', start);
  return names.substr(start, end == std::string::npos ? end : end - start);
}

// The row of a name in "a|b|c", or -1.
inline int favorite_index(const std::string &names, const std::string &name) {
  if (name.empty()) return -1;
  size_t start = 0;
  for (int i = 0;; i++) {
    size_t end = names.find('|', start);
    if (names.compare(start, (end == std::string::npos ? names.size() : end) - start, name) == 0) return i;
    if (end == std::string::npos) return -1;
    start = end + 1;
  }
}

// Low battery, from the averaged rail voltage on battery power: warn once
// under 3.6 V; under 3.4 V for 2 minutes the knob goes to deep
// sleep and stays there until USB power or the battery recovers to 3.7 V
// (a LiPo rests back up a little once the load is gone).
constexpr float BATTERY_WARN_V = 3.60f, BATTERY_EMPTY_V = 3.40f, BATTERY_RECOVER_V = 3.70f;
// Readings under empty in a row (every 5 s, so 2 minutes): the rail can
// read low for a while after USB power goes.
constexpr int EMPTY_READINGS = 24;
enum BatteryAction { BATT_OK = 0, BATT_WARN = 1, BATT_EMPTY = 2 };
// usb: usb_state(). low_count and warned are kept between readings.
inline int battery_check(float v, int usb, int &low_count, bool &warned) {
  if (usb == 1) warned = false;
  if (std::isnan(v) || usb != 0) {
    low_count = 0;
    return BATT_OK;
  }
  if (v < BATTERY_EMPTY_V) {
    if (++low_count >= EMPTY_READINGS) return BATT_EMPTY;
  } else {
    low_count = 0;
  }
  if (v < BATTERY_WARN_V && !warned) {
    warned = true;
    return BATT_WARN;
  }
  return BATT_OK;
}

// After waking from an empty-battery sleep: -1 not known yet (no reading),
// 0 stay awake (USB power, or the battery recovered), 1 sleep again.
inline int empty_wake_action(int usb, float v) {
  if (usb < 0 || std::isnan(v)) return -1;
  if (usb == 1 || v >= BATTERY_RECOVER_V) return 0;
  return 1;
}

// ---- Wi-Fi in another room --------------------------------------------------

// Carried to another room, the knob keeps to the access point it had until
// that is lost (ESPHome looks for a closer one only three times, 5 minutes
// apart). This says when to look: the signal is weak, and clearly weaker than
// where it last settled. A knob that stays in a weak spot looks only once.
//
// A start goes straight to the access point used last (fast_connect), which
// may be the wrong one by now. So a start on a weak signal gets one look too.
struct RoamWatch {
  static constexpr float WEAK = -72, DROP = 8;       // dBm, dB
  static constexpr uint32_t REST_MS = 30000;         // between two looks
  float now = NAN, best = NAN;
  uint32_t looked = 0;
  bool did = false;
  int start = 0;  // readings since the start; 3: its look is settled
  void reset() { now = best = NAN; }
  // Every 5 s while connected. True: look for a closer access point.
  bool update(float rssi, bool busy, uint32_t ms) {
    if (std::isnan(rssi) || rssi >= 0 || rssi < -120) return false;
    now = std::isnan(now) ? rssi : now + (rssi - now) * 0.4f;
    if (std::isnan(best) || now > best) best = now;
    if (start < 2) start++;
    if (now > WEAK) start = 3;  // the remembered one is fine
    if (busy || now > WEAK || (start != 2 && best - now < DROP)) return false;
    start = 3;
    if (did && ms - looked < REST_MS) return false;
    did = true;
    looked = ms;
    best = now;  // settled here, unless it moves on
    return true;
  }
};

// ---- What the Wi-Fi did -------------------------------------------------------

// The steps of one connection, for Home Assistant: "0.9 on, 1.2 failed: not
// found (201), 3.8 search done, 4.6 address". Seconds since the start, or
// since the connection was lost. A state in Home Assistant holds 255 letters.
struct WifiLog {
  char text[241] = {};
  size_t len = 0;
  bool full = false;
  uint32_t from = 0;
  void begin(uint32_t ms) {
    len = 0;
    text[0] = 0;
    full = false;
    from = ms;
  }
  void add(uint32_t ms, const char *what) {
    if (full) return;
    char step[64];
    uint32_t t = (ms - from) / 100;
    int n = snprintf(step, sizeof(step), "%s%u.%u %s", len ? ", " : "", (unsigned) (t / 10),
                     (unsigned) (t % 10), what);
    if (n < 0) return;
    if (n >= (int) sizeof(step)) n = sizeof(step) - 1;
    if (len + n + 5 >= sizeof(text)) {  // room for the dots
      memcpy(text + len, ", ...", 6);
      len += 5;
      full = true;
      return;
    }
    memcpy(text + len, step, n);
    len += n;
    text[len] = 0;
  }
};
// The driver's reasons (wifi_err_reason_t) that come up in practice.
inline const char *wifi_reason(int reason) {
  switch (reason) {
    case 2: return "login expired";
    case 3: case 8: return "left";
    case 4: return "idle";
    case 15: case 204: return "password check timed out";
    case 200: return "signal lost";
    case 201: return "not found";
    case 202: return "login refused";
    case 203: return "joining refused";
    case 205: return "no answer";
    default: return "other";
  }
}

// A wake reuses the address the router gave last (lease_cache). If Home
// Assistant hasn't connected 8 s after Wi-Fi did, the address may be someone
// else's by now: ask the router again, once per start. ha_ms, wifi_ms: when
// each first connected, 0: not yet.
inline bool address_suspect(bool remembered, bool asked, uint32_t wifi_ms, uint32_t ha_ms, uint32_t now) {
  return remembered && !asked && wifi_ms != 0 && ha_ms == 0 && now - wifi_ms >= 8000;
}

// ---- The wake-up screen ----------------------------------------------------

// Light circles the edge while the knob connects, around a small house. Once
// Home Assistant is there the ring closes and the house grows with it, and it
// is done when the ring is: that is when the speaker's status has come. It
// never makes anyone wait: 10 s without Home Assistant and the main screen
// comes up as it is. Drawn by knob_wake.h.
struct WakeShow {
  static constexpr uint32_t GIVE_UP_MS = 10000, SAY_MS = 4000, STATUS_MS = 1500;
  static constexpr float NEARLY = 0.75f, HOUSE_FULL = 1.9f, TAIL = 125;
  bool on = false;
  bool connected = false;      // ended with the speaker's status shown
  uint32_t start_ms = 0, last_ms = 0, closing_ms = 0;
  float head = 0, tail = 0;    // degrees, clockwise from the top
  float close = 0;             // 0..1: how far the ring has closed
  float bright = 0;            // of the light, 0..1
  float house = 0.22f, glow = 0;  // its size (1: 86 px) and brightness
  float house0 = 0.22f, glow0 = 0;
  int steps = 0;               // dial clicks made meanwhile

  static float ease(float x) { return x >= 1 ? 1 : x <= 0 ? 0 : 1 - (1 - x) * (1 - x); }
  void begin(uint32_t now) {
    *this = WakeShow();
    on = true;
    start_ms = last_ms = now;
  }
  // Turns wait for the volume; not so many that it would jump.
  void turn(int n) {
    steps += n;
    if (steps > 5) steps = 5;
    if (steps < -5) steps = -5;
  }
  // Half the pictures between Wi-Fi and Home Assistant: drawing takes time
  // that connecting needs.
  bool skip(uint32_t now, bool wifi, bool ha) const {
    return on && closing_ms == 0 && wifi && !ha && now - last_ms < 60;
  }
  float span() const { return tail + (360 - tail) * ease(close); }
  // now: since the knob started. False when it is over.
  bool step(uint32_t now, bool ha, bool ready) {
    if (!on) return false;
    // A busy moment (joining Wi-Fi) must not make the light jump.
    uint32_t dt = now - last_ms;
    if (dt > 100) dt = 100;
    last_ms = now;
    if (closing_ms == 0 && ha) {
      closing_ms = now != 0 ? now : 1;
      house0 = house;
      glow0 = glow;
    }
    if (closing_ms == 0) {
      if (now >= GIVE_UP_MS) return on = false;
      float t = (now - start_ms) / 1000.0f;
      bright = ease(t / 0.35f);
      head += dt * 0.24f;  // once around in 1.5 s
      if (head >= 720) head -= 360;
      tail = TAIL * ease(t / 0.6f);
      house = 0.22f + 0.2f * ease(t / 4);
      glow = bright * (0.35f + 0.25f * ease(t / 3));
      return true;
    }
    float limit = ready || now - closing_ms >= STATUS_MS ? 1.0f : NEARLY;
    close += dt / 400.0f;
    if (close > limit) close = limit;
    house = house0 + (HOUSE_FULL - house0) * ease(close);
    glow = glow0 + (1 - glow0) * ease(close);
    if (close < 1) return true;
    connected = ready;
    return on = false;
  }
  // What it's waiting for, once that takes long. "": nothing to say.
  const char *message(uint32_t now, bool wifi) const {
    if (!on || closing_ms != 0 || now < SAY_MS) return "";
    return wifi ? "Waiting for Home Assistant" : "Looking for Wi-Fi";
  }
};

// ---- "Go to sleep" from Home Assistant ----------------------------------------

// Why the knob can't sleep now, or nullptr: it can. usb: 1 on, 0 off, -1
// not known yet.
inline const char *sleep_now_blocked(int usb, bool updating, bool timer) {
  if (updating) return "Updating: staying awake";
  if (usb == 1) return "On USB power: staying awake";
  if (usb < 0) return "Just started: try again";
  if (timer) return "Sleep timer is on: staying awake";
  return nullptr;
}
// Asked at asked_ms (0: not): sleep once the message was up for a moment,
// unless the knob was used meanwhile.
inline bool sleep_now_cancelled(uint32_t asked_ms, uint32_t input_ms) {
  return asked_ms != 0 && (int32_t) (input_ms - asked_ms) > 0;
}
inline bool sleep_now_due(uint32_t asked_ms, uint32_t input_ms, uint32_t now) {
  return asked_ms != 0 && !sleep_now_cancelled(asked_ms, input_ms) && now - asked_ms >= 1500;
}

// ---- Idle screens and swipes ------------------------------------------------

// What the main screen (0) or the big album art (8) should become after
// idle ms: 8 the big art (only with music playing and a picture), 3 the
// clock, or the same mode. Other modes are left alone.
inline int idle_view(int mode, uint32_t idle, bool art, uint32_t art_ms, uint32_t clock_ms) {
  if (mode != 0 && mode != 8) return mode;
  if (idle > clock_ms) return 3;
  if (mode == 0 && art && idle > art_ms) return 8;
  return mode;
}
// The speaker a swipe goes to: dir 1 next, -1 previous, wrapping around.
inline int swipe_target(int index, int count, int dir) {
  if (count <= 0) return 0;
  return ((index + dir) % count + count) % count;
}
// The speaker cards: the dial moves through them, and resting on one chooses
// it. The chosen card stays up a while, so a hand coming from the dial has
// time to hold it and move the music. Left alone without a turn they close.
// ms is the time since the last turn or touch, or since the card was chosen.
constexpr uint32_t CARD_SETTLE_MS = 1000, CARD_CLOSE_MS = 4000, CARD_LINGER_MS = 3000;
// A click just after a card was chosen was meant for the cards, not for the
// new speaker's volume.
constexpr uint32_t CARD_GUARD_MS = 600;
// Started from rest, the dial can roll through a second notch before the hand
// feels the first (measured: 146 ms later). For the volume an extra step
// hardly shows, and a fast turn needs every pulse, but on the cards it skips
// a speaker. There, one extra click soon after a first one is dropped, and so
// are clicks closer together than a hand makes on purpose.
constexpr uint32_t CARD_CLICK_GAP_MS = 50, CARD_REST_MS = 350, CARD_ROLL_MS = 250;
struct ClickGate {
  uint32_t last = 0;
  bool any = false, first = false;
  bool pass(uint32_t now) {
    uint32_t gap = now - last;
    bool rest = !any || gap >= CARD_REST_MS;
    if (!rest && gap < CARD_CLICK_GAP_MS) return false;
    bool roll = first && !rest && gap < CARD_ROLL_MS;
    any = true;
    last = now;
    first = rest;
    return !roll;
  }
};
// Which picture a card gets, from its type label (the blueprint's
// speaker_types): a group or pair, a WiiM, an Echo, or any speaker.
enum CardIcon { ICON_SPEAKER, ICON_GROUP, ICON_WIIM, ICON_ALEXA };
inline CardIcon card_icon(const std::string &type) {
  auto has = [&](const char *s) { return type.find(s) != std::string::npos; };
  if (has(" group") || has("stereo pair")) return ICON_GROUP;
  if (has("WiiM")) return ICON_WIIM;
  return type.rfind("Alexa", 0) == 0 ? ICON_ALEXA : ICON_SPEAKER;
}
enum CardAction { CARD_WAIT, CARD_CHOOSE, CARD_CLOSE };
inline CardAction card_action(bool turned, bool chosen, uint32_t ms) {
  if (turned) return ms >= CARD_SETTLE_MS ? CARD_CHOOSE : CARD_WAIT;
  return ms >= (chosen ? CARD_LINGER_MS : CARD_CLOSE_MS) ? CARD_CLOSE : CARD_WAIT;
}
// Swipes waiting for Home Assistant, at most 4 either way.
inline int queue_swipe(int queued, int dir) {
  int n = queued + dir;
  return n > 4 ? 4 : n < -4 ? -4 : n;
}

// A tap on the art: play (true) or pause? While an earlier tap still waits
// for the speaker, the screen shows the play symbol, so a tap means play,
// whichever way that earlier tap went.
inline bool tap_wants_play(bool playing, bool waiting) { return waiting || !playing; }
// The play symbol over the art: while paused, or while a tap waits.
inline bool overlay_shown(bool playing, bool has_title, bool waiting) {
  return waiting || (!playing && has_title);
}

// Put an RGB565 picture (stride in pixels) of at most size x size in the
// middle of a size x size one, on black.
inline void center_rgb565(const uint16_t *src, int w, int h, int stride, uint16_t *dst, int size) {
  const int left = (size - w) / 2, top = (size - h) / 2;
  for (int y = 0; y < size; y++) {
    uint16_t *row = dst + y * size;
    const bool in = y >= top && y < top + h;
    if (!in || w < size) std::memset(row, 0, size * sizeof(uint16_t));
    if (in) std::memcpy(row + left, src + (y - top) * stride, w * sizeof(uint16_t));
  }
}

// Shrink an RGB565 picture (stride in pixels) to size x size, each pixel
// the average of the ones it covers.
inline void shrink_rgb565(const uint16_t *src, int w, int h, int stride, uint16_t *dst, int size) {
  for (int y = 0; y < size; y++) {
    int y0 = y * h / size, y1 = (y + 1) * h / size;
    for (int x = 0; x < size; x++) {
      int x0 = x * w / size, x1 = (x + 1) * w / size;
      uint32_t r = 0, g = 0, b = 0, n = 0;
      for (int j = y0; j < y1; j++) {
        for (int i = x0; i < x1; i++) {
          uint16_t p = src[j * stride + i];
          r += p >> 11;
          g += (p >> 5) & 0x3F;
          b += p & 0x1F;
          n++;
        }
      }
      if (n == 0) n = 1;
      dst[y * size + x] = (uint16_t) (((r + n / 2) / n) << 11 | ((g + n / 2) / n) << 5 | ((b + n / 2) / n));
    }
  }
}

// Round the corners of a square picture onto black, with soft edges.
inline void round_corners(uint16_t *px, int size, int radius) {
  for (int y = 0; y < radius; y++) {
    for (int x = 0; x < radius; x++) {
      float dx = radius - x - 0.5f, dy = radius - y - 0.5f;
      float in = radius - std::sqrt(dx * dx + dy * dy) + 0.5f;  // 1 inside, 0 outside
      if (in >= 1) continue;
      uint32_t k = in <= 0 ? 0 : (uint32_t) (in * 32);
      for (int i : {y * size + x, y * size + size - 1 - x, (size - 1 - y) * size + x,
                    (size - 1 - y) * size + size - 1 - x}) {
        uint32_t p = px[i];
        px[i] = (uint16_t) (((p >> 11) * k / 32) << 11 | (((p >> 5) & 0x3F) * k / 32) << 5 |
                            ((p & 0x1F) * k / 32));
      }
    }
  }
}

// What identifies a cover. Home Assistant's link ends in a hash of the
// picture ("...&cache=1a2b"), the same on every speaker; the rest of the
// link differs by speaker. Without one, the whole link.
inline std::string art_key(const std::string &path) {
  size_t at = path.find("cache=");
  if (at == std::string::npos) return path;
  at += 6;
  size_t end = path.find('&', at);
  std::string key = path.substr(at, end == std::string::npos ? end : end - at);
  return key.empty() ? path : key;
}

// ---- Deep sleep ------------------------------------------------------------

// Sleep after: the choices the Display page cycles through. Only on battery.
constexpr int SLEEP_CHOICES = 5;
constexpr int SLEEP_DEFAULT = 3;  // 1 hour
constexpr int SLEEP_DEFAULT_1_0 = 1;  // firmware 1.0 shipped with 15 min
inline int sleep_after_seconds(int i) {
  static const int s[SLEEP_CHOICES] = {300, 900, 1800, 3600, 0};
  return (i >= 0 && i < SLEEP_CHOICES) ? s[i] : s[SLEEP_DEFAULT];
}
inline const char *sleep_after_label(int i) {
  static const char *l[SLEEP_CHOICES] = {"5 min", "15 min", "30 min", "1 hour", "Never"};
  return (i >= 0 && i < SLEEP_CHOICES) ? l[i] : l[SLEEP_DEFAULT];
}
inline int sleep_after_next(int i, int step) {
  int n = (i + step) % SLEEP_CHOICES;
  return n < 0 ? n + SLEEP_CHOICES : n;
}
// Decides when to deep sleep. Only on battery (usb 0, not unknown), and up
// for at least a minute, so a knob can always be reached after it starts.
// While music plays the knob stays awake, so a skip works at once, and the
// Sleep after time starts when the music stops. Two limits protect the
// battery: untouched for 4 hours, music no longer counts; and on a low
// battery it doesn't count either, and 15 minutes idle is enough.
constexpr uint32_t SLEEP_MUSIC_MAX_MS = 4u * 3600u * 1000u;
constexpr int SLEEP_LOW_PCT = 20;
constexpr int SLEEP_LOW_SECONDS = 900;
// The battery reading dips for a minute or so when the knob is busy: low
// only counts once it lasts.
constexpr uint32_t SLEEP_LOW_FOR_MS = 180000;
struct SleepWatch {
  uint32_t music_ms = 0;  // when music was last known to play
  bool music = false;     // it has played since the knob started
  uint32_t low_ms = 0;    // low since
  bool low = false;
  // Every second. `playing` only while Home Assistant is connected, `pct`
  // as BatteryMeter::percent().
  bool due(bool playing, uint32_t input_ms, uint32_t now, int idx, int usb, int pct) {
    if (playing) {
      music = true;
      music_ms = now;
    }
    bool is_low = usb == 0 && pct >= 0 && pct < SLEEP_LOW_PCT;
    if (is_low && !low) low_ms = now;
    low = is_low;
    int s = sleep_after_seconds(idx);
    if (s <= 0 || usb != 0 || now < 60000) return false;
    bool save = low && now - low_ms >= SLEEP_LOW_FOR_MS;
    if (save && s > SLEEP_LOW_SECONDS) s = SLEEP_LOW_SECONDS;
    uint32_t idle = now - input_ms;
    uint32_t quiet = idle;
    if (music && !save && idle < SLEEP_MUSIC_MAX_MS && now - music_ms < idle) quiet = now - music_ms;
    return quiet >= (uint32_t) s * 1000u;
  }
};

// ---- Song position, jumping to a spot, sleep timer --------------------------

// Where the song is now: the last known position plus what has played since.
inline int song_position(int pos, int duration, bool playing, uint32_t since_ms) {
  int p = pos + (playing ? (int) (since_ms / 1000) : 0);
  return p < 0 ? 0 : p > duration ? duration : p;
}
// "1:05". Minutes run on past an hour: "75:30".
inline std::string clock_text(int s) {
  if (s < 0) s = 0;
  char buf[16];
  snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
  return buf;
}
// Seconds per click: a song takes about a turn of the dial.
inline int seek_step(int duration) {
  return duration <= 600 ? 5 : duration <= 1800 ? 15 : duration <= 5400 ? 30 : 60;
}
// The dial moves to round times (from 1:23 to 1:25, not 1:28), and stops
// just short of the end, or a jump there would skip the song.
inline int seek_move(int at, int duration, int clicks) {
  int step = seek_step(duration), last = duration > 3 ? duration - 3 : 0;
  int from = clicks > 0 ? at / step : (at + step - 1) / step;
  int to = (from + clicks) * step;
  return to < 0 ? 0 : to > last ? last : to;
}
// Picking a spot or a sleep time: nothing is sent while the dial turns. Once
// it rests this long the choice counts; without a turn the screen closes.
constexpr uint32_t PICK_SETTLE_MS = 1500, PICK_CLOSE_MS = 6000;

// Sleep timer, minutes; 0 is off.
constexpr int TIMER_CHOICES = 10;
inline int timer_choice(int i) {
  static const int m[TIMER_CHOICES] = {0, 5, 10, 15, 20, 30, 45, 60, 90, 120};
  return m[i < 0 ? 0 : i >= TIMER_CHOICES ? TIMER_CHOICES - 1 : i];
}
// From any number of minutes (a running timer's 27) to the next choice.
inline int timer_move(int minutes, int clicks) {
  int i = 0;
  if (clicks > 0) {
    while (i < TIMER_CHOICES - 1 && timer_choice(i + 1) <= minutes) i++;
  } else {
    while (i < TIMER_CHOICES - 1 && timer_choice(i) < minutes) i++;
  }
  return timer_choice(i + clicks);
}
// Whole minutes left, rounded up, so it says 30 at the start and 1 at the end.
inline int timer_left(int32_t ms) { return ms <= 0 ? 0 : (ms + 59999) / 60000; }

// The sleep timer goes with the music when a hold moves it. Home Assistant
// can refuse the move, so the timer waits until the music plays there.
constexpr uint32_t MOVE_WATCH_MS = 30000;
struct MoveWatch {
  int to = -1;  // the speaker asked for; -1 none
  uint32_t at = 0;
  void asked(int index, uint32_t now) {
    to = index;
    at = now;
  }
  // For each status. True: the music has moved there.
  bool arrived(int index, bool playing, uint32_t now) {
    if (to >= 0 && now - at > MOVE_WATCH_MS) to = -1;
    if (to < 0 || index != to || !playing) return false;
    to = -1;
    return true;
  }
};
inline MoveWatch move_watch;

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
