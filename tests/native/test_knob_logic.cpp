// Unit tests for esphome/knob_logic.h, the knob's pure logic.
// Built and run by tests/test_firmware_logic.py, or by hand:
//   c++ -std=c++17 -I esphome tests/native/test_knob_logic.cpp -o /tmp/t && /tmp/t
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <limits>

#include "knob_logic.h"

using namespace knob;

static int failures = 0, checks = 0;

#define CHECK_EQ(actual, expected)                                            \
  do {                                                                        \
    ++checks;                                                                 \
    auto a_ = (actual);                                                       \
    auto e_ = (expected);                                                     \
    if (!(a_ == e_)) {                                                        \
      ++failures;                                                             \
      std::printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #actual,      \
                  #expected);                                                 \
    }                                                                         \
  } while (0)

#define CHECK_STR(actual, expected) CHECK_EQ(std::strcmp((actual), (expected)), 0)

static void test_gestures() {
  CHECK_EQ(classify(0, 0), TAP);
  CHECK_EQ(classify(40, 40), TAP);           // the edge still counts as a tap
  CHECK_EQ(classify(-120, 10), SWIPE_LEFT);
  CHECK_EQ(classify(120, -30), SWIPE_RIGHT);
  CHECK_EQ(classify(10, -120), SWIPE_UP);
  CHECK_EQ(classify(-20, 90), SWIPE_DOWN);
  CHECK_EQ(classify(80, 80), OTHER);         // diagonal: neither swipe
  CHECK_EQ(classify(80, 41), OTHER);         // not twice as long across
  CHECK_EQ(classify(81, 40), SWIPE_RIGHT);
}

static void test_tap_zones() {
  CHECK_EQ(main_tap_zone(40, 180), ZONE_PREVIOUS);
  CHECK_EQ(main_tap_zone(320, 180), ZONE_NEXT);
  CHECK_EQ(main_tap_zone(180, 180), ZONE_PLAY_PAUSE);
  // Above and below the art band, the edges play or pause too.
  CHECK_EQ(main_tap_zone(40, 60), ZONE_PLAY_PAUSE);
  CHECK_EQ(main_tap_zone(320, 300), ZONE_PLAY_PAUSE);
  CHECK_EQ(main_tap_zone(89, 91), ZONE_PREVIOUS);
  CHECK_EQ(main_tap_zone(90, 91), ZONE_PLAY_PAUSE);
}

static void test_settings_rows() {
  CHECK_EQ(settings_row_at(20), -1);   // the title
  CHECK_EQ(settings_row_at(56), 0);
  CHECK_EQ(settings_row_at(77), 0);    // middle of row 0 (58-96)
  CHECK_EQ(settings_row_at(120), 1);
  CHECK_EQ(settings_row_at(160), 2);
  CHECK_EQ(settings_row_at(200), 3);
  CHECK_EQ(settings_row_at(245), 4);
  CHECK_EQ(settings_row_at(287), 5);
  CHECK_EQ(settings_row_at(307), 5);
  CHECK_EQ(settings_row_at(308), -1);  // below the last row

  // Vibration: rows match the action bits, swipe starts off, a toggle
  // flips only its own row, and a row outside the page changes nothing.
  CHECK_EQ(1 << 0, VIBE_DIAL);
  CHECK_EQ(1 << 1, VIBE_PLAY);
  CHECK_EQ(1 << 2, VIBE_SKIP);
  CHECK_EQ(1 << 3, VIBE_SWIPE);
  CHECK_EQ(1 << 4, VIBE_HOLD);
  CHECK_EQ(vibe_on(VIBE_DEFAULT, VIBE_SWIPE), false);
  CHECK_EQ(vibe_on(VIBE_DEFAULT, VIBE_DIAL) && vibe_on(VIBE_DEFAULT, VIBE_HOLD), true);
  CHECK_EQ(vibe_toggle(VIBE_DEFAULT, 3), VIBE_DEFAULT | VIBE_SWIPE);
  CHECK_EQ(vibe_toggle(VIBE_DEFAULT, 0), VIBE_DEFAULT & ~VIBE_DIAL);
  CHECK_EQ(vibe_toggle(vibe_toggle(VIBE_DEFAULT, 2), 2), VIBE_DEFAULT);
  CHECK_EQ(vibe_toggle(VIBE_DEFAULT, 5), VIBE_DEFAULT);
  CHECK_EQ(vibe_toggle(VIBE_DEFAULT, -1), VIBE_DEFAULT);
  // Every row's own middle maps to that row.
  for (int r = 0; r < SETTINGS_ROWS; r++) CHECK_EQ(settings_row_at(58 + 42 * r + 19), r);
}

static void test_battery() {
  CHECK_EQ(battery_percent(std::numeric_limits<float>::quiet_NaN()), -1);
  CHECK_EQ(battery_percent(4.70f), 101);  // on USB
  CHECK_EQ(battery_percent(4.36f), 101);
  // USB power with a margin (-1 unknown, 0 off, 1 on).
  CHECK_EQ(usb_state(-1, 4.70f), 1);
  CHECK_EQ(usb_state(-1, 3.90f), 0);
  CHECK_EQ(usb_state(-1, 4.30f), 0);
  CHECK_EQ(usb_state(0, 4.30f), 0);   // in the margin: unchanged
  CHECK_EQ(usb_state(1, 4.30f), 1);
  CHECK_EQ(usb_state(1, 4.20f), 0);
  CHECK_EQ(usb_state(0, 4.40f), 1);
  CHECK_EQ(usb_state(1, std::numeric_limits<float>::quiet_NaN()), 1);
  CHECK_EQ(battery_percent(4.30f), 100);
  CHECK_EQ(battery_percent(4.20f), 100);
  CHECK_EQ(battery_percent(3.85f), 60);
  CHECK_EQ(battery_percent(3.80f), 47);   // halfway from 35 to 60
  CHECK_EQ(battery_percent(3.30f), 0);
  CHECK_EQ(battery_percent(3.00f), 0);
  // Never goes down as the voltage goes up.
  int last = 0;
  for (float v = 3.0f; v <= 4.35f; v += 0.01f) {
    int p = battery_percent(v);
    CHECK_EQ(p >= last, true);
    CHECK_EQ(p >= 0 && p <= 100, true);
    last = p;
  }
}

static void test_wifi_quality() {
  CHECK_STR(wifi_quality(-50), "Good");
  CHECK_STR(wifi_quality(-70), "Fair");
  CHECK_STR(wifi_quality(-80), "Weak");
  CHECK_STR(wifi_quality(-67), "Fair");  // boundaries go to the lower grade
  CHECK_STR(wifi_quality(-75), "Weak");
}

static void test_hues() {
  CHECK_EQ(wrap_hue(0), 0);
  CHECK_EQ(wrap_hue(360), 0);
  CHECK_EQ(wrap_hue(365), 5);
  CHECK_EQ(wrap_hue(-5), 355);
  CHECK_EQ(wrap_hue(-725), 355);
  CHECK_STR(hue_name(DEFAULT_HUE), "Amber");
  CHECK_STR(hue_name(205), "Meter blue");
  CHECK_STR(hue_name(0), "Red");
  CHECK_STR(hue_name(355), "Red");
  CHECK_STR(hue_name(120), "Green");
  CHECK_STR(hue_name(-155), "Meter blue");  // wraps to 205
  for (int h = -360; h < 720; h++) CHECK_EQ(hue_name(h) != nullptr, true);
}

static void test_ring_touch() {
  CHECK_EQ(touch_hue(180, 10), 0);     // top
  CHECK_EQ(touch_hue(350, 180), 90);   // right
  CHECK_EQ(touch_hue(180, 350), 180);  // bottom
  CHECK_EQ(touch_hue(10, 180), 270);   // left
  CHECK_EQ(touch_hue(300, 60), 45);
  CHECK_EQ(touch_radius(180, 180), 0);
  CHECK_EQ(touch_radius(180, 10), 170);
  CHECK_EQ(touch_radius(180, 180 - RING_INNER) >= RING_INNER, true);
  CHECK_EQ(touch_radius(200, 200) < RING_INNER, true);  // the middle: done
}

static void test_colours() {
  CHECK_EQ(hsv_to_rgb(0, 100, 100), 0xFF0000u);
  CHECK_EQ(hsv_to_rgb(120, 100, 100), 0x00FF00u);
  CHECK_EQ(hsv_to_rgb(240, 100, 100), 0x0000FFu);
  CHECK_EQ(hsv_to_rgb(60, 100, 100), 0xFFFF00u);
  CHECK_EQ(hsv_to_rgb(0, 0, 100), 0xFFFFFFu);
  CHECK_EQ(hsv_to_rgb(0, 0, 0), 0x000000u);
  CHECK_EQ(hsv_to_rgb(360, 100, 100), 0xFF0000u);
  // The default accent is the original amber (#FFB547) to within a step.
  unsigned a = accent_rgb(DEFAULT_HUE);
  CHECK_EQ(a >> 16, 0xFFu);
  CHECK_EQ(std::abs((int) ((a >> 8) & 0xFF) - 0xB5) <= 4, true);
  CHECK_EQ(std::abs((int) (a & 0xFF) - 0x47) <= 2, true);
  // Every accent is bright enough to read on black: its brightest
  // channel is full and the colour is never grey.
  for (int h = 0; h < 360; h++) {
    unsigned c = accent_rgb(h);
    unsigned r = c >> 16, g = (c >> 8) & 0xFF, b = c & 0xFF;
    unsigned hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
    unsigned lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
    CHECK_EQ(hi, 0xFFu);
    CHECK_EQ(hi - lo > 150, true);
  }
}

static void test_art_url() {
  const std::string path = "/api/media_player_proxy/media_player.wiim?token=abc&cache=1";
  // Nothing to show.
  CHECK_STR(knob::art_url("", "", "10.0.0.5").c_str(), "");
  // The connected Home Assistant's address, on 8123.
  CHECK_STR(knob::art_url(path, "", "10.0.0.5").c_str(),
            "http://10.0.0.5:8123/api/media_player_proxy/media_player.wiim?token=abc&cache=1");
  // IPv4-mapped IPv6 is shown as plain IPv4.
  CHECK_STR(knob::art_url("/a.jpg", "", "::ffff:10.0.0.2").c_str(), "http://10.0.0.2:8123/a.jpg");
  // IPv6 needs brackets.
  CHECK_STR(knob::art_url("/a.jpg", "", "fe80::1").c_str(), "http://[fe80::1]:8123/a.jpg");
  // A configured ha_url wins, with or without a trailing slash.
  CHECK_STR(knob::art_url("/a.jpg", "https://ha.example.com", "10.0.0.5").c_str(),
            "https://ha.example.com/a.jpg");
  CHECK_STR(knob::art_url("/a.jpg", "http://10.1.1.1:8123/", "").c_str(), "http://10.1.1.1:8123/a.jpg");
  // No configured URL and no connection: homeassistant.local.
  CHECK_STR(knob::art_url("/a.jpg", "", "").c_str(), "http://homeassistant.local:8123/a.jpg");
  // Full URLs pass through untouched.
  CHECK_STR(knob::art_url("https://i.scdn.co/image/x", "", "10.0.0.5").c_str(), "https://i.scdn.co/image/x");
  CHECK_STR(knob::art_url("http://wiim.local/cover.jpg", "http://x", "").c_str(), "http://wiim.local/cover.jpg");
  // A relative path without a leading slash still gets one.
  CHECK_STR(knob::art_url("api/x", "", "1.2.3.4").c_str(), "http://1.2.3.4:8123/api/x");
}

static void test_battery_icon() {
  CHECK_STR(battery_icon(101), "\uF0E7");
  CHECK_STR(battery_icon(-1), "");
  CHECK_STR(battery_icon(100), "\uF240");
  CHECK_STR(battery_icon(70), "\uF241");
  CHECK_STR(battery_icon(50), "\uF242");
  CHECK_STR(battery_icon(20), "\uF243");
  CHECK_STR(battery_icon(5), "\uF244");
  CHECK_STR(battery_icon(0), "\uF244");
  // Every reading the curve can give has an icon.
  for (float v = 3.0f; v < 4.6f; v += 0.01f) CHECK_EQ(battery_icon(battery_percent(v))[0] != '\0', true);
}

static void test_display_settings() {
  CHECK_EQ(screen_off_seconds(SCREEN_OFF_DEFAULT), 120);
  CHECK_EQ(screen_off_seconds(0), 30);
  CHECK_EQ(screen_off_seconds(5), 0);
  CHECK_EQ(screen_off_seconds(-1), 120);
  CHECK_EQ(screen_off_seconds(99), 120);
  CHECK_STR(screen_off_label(5), "Never");
  CHECK_STR(screen_off_label(42), "2 min");
  CHECK_EQ(screen_off_next(5, 1), 0);
  CHECK_EQ(screen_off_next(0, -1), 5);
  CHECK_EQ(screen_off_next(2, 3), 5);
  for (int i = 0; i < SCREEN_OFF_CHOICES; i++) CHECK_EQ(screen_off_label(i)[0] != '\0', true);
  CHECK_EQ(backlight_ceiling(false, -20.0f), 1.0f);
  CHECK_EQ(backlight_ceiling(true, NAN), 1.0f);
  CHECK_EQ(backlight_ceiling(true, 10.0f), 1.0f);
  CHECK_EQ(backlight_ceiling(true, -1.0f), 1.0f);
  CHECK_EQ(backlight_ceiling(true, -10.0f), NIGHT_CEILING);
  // Display rows use the same row geometry as Settings.
  for (int r = 0; r < DISPLAY_ROWS; r++) CHECK_EQ(settings_row_at(58 + 42 * r + 19), r);
}

static void test_wave() {
  // Always within bounds, and it moves.
  int changed = 0;
  for (uint32_t t = 0; t < 5000; t += 37)
    for (int b = 0; b < WAVE_BARS; b++) {
      int h = wave_height(b, t);
      CHECK_EQ(h >= WAVE_MIN && h <= WAVE_MAX, true);
      if (t > 0 && h != wave_height(b, t - 37)) changed++;
    }
  CHECK_EQ(changed > 500, true);
  // A standing wave: symmetric about the middle bar.
  for (uint32_t t = 0; t < 3000; t += 101)
    for (int b = 0; b < WAVE_BARS / 2; b++) CHECK_EQ(wave_height(b, t), wave_height(WAVE_BARS - 1 - b, t));
}


static void test_turn_volume() {
  CHECK_EQ(knob::shown_volume(-1, 3, 2), -1);
  CHECK_EQ(knob::shown_volume(50, 0, 2), 50);
  CHECK_EQ(knob::shown_volume(50, 3, 2), 56);
  CHECK_EQ(knob::shown_volume(50, -4, 5), 30);
  CHECK_EQ(knob::shown_volume(98, 5, 2), 100);
  CHECK_EQ(knob::shown_volume(3, -5, 2), 0);
  CHECK_EQ(knob::learn_step(50, 56, 3, 2), 2);
  CHECK_EQ(knob::learn_step(50, 65, 3, 2), 5);
  CHECK_EQ(knob::learn_step(50, 40, -2, 2), 5);
  CHECK_EQ(knob::learn_step(50, 51, 1, 4), 1);
  CHECK_EQ(knob::learn_step(96, 100, 5, 3), 3);   // hit the top: keep
  CHECK_EQ(knob::learn_step(4, 0, -5, 3), 3);     // hit the bottom: keep
  CHECK_EQ(knob::learn_step(50, 50, 2, 3), 3);    // no change: keep
  CHECK_EQ(knob::learn_step(50, 54, -2, 3), 3);   // wrong way (someone else): keep
  CHECK_EQ(knob::learn_step(-1, 54, 2, 3), 3);
  CHECK_EQ(knob::learn_step(10, 90, 1, 3), 10);   // capped
  CHECK_EQ(knob::learn_step(50, 52, 0, 3), 3);
}

int main() {
  test_turn_volume();
  test_wave();
  test_display_settings();
  test_battery_icon();
  test_gestures();
  test_tap_zones();
  test_settings_rows();
  test_battery();
  test_wifi_quality();
  test_hues();
  test_ring_touch();
  test_colours();
  test_art_url();
  std::printf("%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
