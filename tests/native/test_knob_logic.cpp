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

static void test_cards() {
  // The name and dots open the cards; the art below still plays or pauses.
  CHECK_EQ(main_tap_zone(180, 45), ZONE_SPEAKER);
  CHECK_EQ(main_tap_zone(60, 99), ZONE_SPEAKER);
  CHECK_EQ(main_tap_zone(180, 100), ZONE_PLAY_PAUSE);
  CHECK_EQ(card_action(true, false, 999), CARD_WAIT);
  CHECK_EQ(card_action(true, false, 1000), CARD_CHOOSE);
  CHECK_EQ(card_action(false, false, 3999), CARD_WAIT);
  CHECK_EQ(card_action(false, false, 4000), CARD_CLOSE);
  // Chosen: it stays 3 s more, and turning on goes to the next card.
  CHECK_EQ(card_action(false, true, 2999), CARD_WAIT);
  CHECK_EQ(card_action(false, true, 3000), CARD_CLOSE);
  CHECK_EQ(card_action(true, true, 1000), CARD_CHOOSE);
  CHECK_EQ(card_icon("WiiM Mini"), ICON_WIIM);
  CHECK_EQ(card_icon("Alexa · Echo Studio"), ICON_ALEXA);
  CHECK_EQ(card_icon("Alexa group · 4 speakers"), ICON_GROUP);
  CHECK_EQ(card_icon("Alexa stereo pair"), ICON_GROUP);
  CHECK_EQ(card_icon("Sonos · Era 100"), ICON_SPEAKER);
  CHECK_EQ(card_icon(""), ICON_SPEAKER);
  // From rest, a second notch 146 ms later is the same turn of the hand.
  ClickGate g;
  CHECK_EQ((int) g.pass(1000), 1);
  CHECK_EQ((int) g.pass(1146), 0);
  // Only one is dropped: turning on moves a card per click again.
  CHECK_EQ((int) g.pass(1290), 1);
  CHECK_EQ((int) g.pass(1400), 1);
  CHECK_EQ((int) g.pass(1410), 0);  // too soon to be a click
  // Single clicks at the owner's pace (412-1005 ms) all count.
  ClickGate h;
  for (uint32_t at : {5000u, 6005u, 6647u, 7059u}) CHECK_EQ((int) h.pass(at), 1);
  // As do steady ones slower than the roll.
  ClickGate k;
  for (uint32_t at : {5000u, 5260u, 5520u}) CHECK_EQ((int) k.pass(at), 1);
  // The song's bar and title, right under the album art.
  CHECK_EQ(main_tap_zone(180, 243), ZONE_PLAY_PAUSE);
  CHECK_EQ(main_tap_zone(180, 251), ZONE_SONG);
  CHECK_EQ(main_tap_zone(100, 295), ZONE_SONG);
  CHECK_EQ(main_tap_zone(180, 320), ZONE_PLAY_PAUSE);
  CHECK_EQ(song_position(60, 180, true, 9999), 69);
  CHECK_EQ(song_position(60, 180, false, 9999), 60);
  CHECK_EQ(song_position(175, 180, true, 60000), 180);
  CHECK_EQ((int) (clock_text(65) == "1:05"), 1);
  CHECK_EQ((int) (clock_text(4530) == "75:30"), 1);
  CHECK_EQ(seek_move(83, 180, 1), 85);
  CHECK_EQ(seek_move(83, 180, -1), 80);
  CHECK_EQ(seek_move(85, 180, 1), 90);
  CHECK_EQ(seek_move(85, 180, -1), 80);
  CHECK_EQ(seek_move(83, 180, 4), 100);
  CHECK_EQ(seek_move(3, 180, -4), 0);
  CHECK_EQ(seek_move(170, 180, 9), 177);
  CHECK_EQ(seek_move(177, 180, -1), 175);
  CHECK_EQ(seek_move(0, 2, 1), 0);
  CHECK_EQ(seek_step(3600), 30);
  CHECK_EQ(timer_move(0, 1), 5);
  CHECK_EQ(timer_move(0, -1), 0);
  CHECK_EQ(timer_move(30, 1), 45);
  CHECK_EQ(timer_move(27, 1), 30);
  CHECK_EQ(timer_move(27, -1), 20);
  CHECK_EQ(timer_move(30, -1), 20);
  CHECK_EQ(timer_move(3, -1), 0);
  CHECK_EQ(timer_move(120, 3), 120);
  CHECK_EQ(timer_left(30 * 60000), 30);
  CHECK_EQ(timer_left(1), 1);
  CHECK_EQ(timer_left(-5), 0);
  // A fast turn moves several cards, round the end either way.
  CHECK_EQ(swipe_target(4, 6, 3), 1);
  CHECK_EQ(swipe_target(1, 6, -9), 4);
}

static void test_top_swipes() {
  CHECK_EQ(main_gesture(40, 0, 0), TAP);
  CHECK_EQ(main_gesture(40, 17, -17), TAP);
  CHECK_EQ(main_gesture(40, -25, 10), SWIPE_LEFT);  // short, along the curve
  CHECK_EQ(main_gesture(40, 60, 50), SWIPE_RIGHT);
  CHECK_EQ(main_gesture(20, 10, 60), SWIPE_DOWN);   // Settings still opens
  CHECK_EQ(main_gesture(60, 5, -40), SWIPE_UP);
  CHECK_EQ(main_gesture(100, -25, 10), TAP);        // lower down, as before
  CHECK_EQ(main_gesture(180, 80, 80), OTHER);
}

static void test_tap_zones() {
  CHECK_EQ(main_tap_zone(40, 180), ZONE_PREVIOUS);
  CHECK_EQ(main_tap_zone(320, 180), ZONE_NEXT);
  CHECK_EQ(main_tap_zone(180, 180), ZONE_PLAY_PAUSE);
  // Above and below the art band, the edges play or pause too.
  CHECK_EQ(main_tap_zone(180, 105), ZONE_PLAY_PAUSE);
  CHECK_EQ(main_tap_zone(320, 300), ZONE_PLAY_PAUSE);
  CHECK_EQ(main_tap_zone(89, 101), ZONE_PREVIOUS);
  CHECK_EQ(main_tap_zone(90, 101), ZONE_PLAY_PAUSE);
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
  CHECK_EQ(battery_percent(4.02f), 100);  // full, with the knob running
  CHECK_EQ(battery_percent(3.85f), 61);
  CHECK_EQ(battery_percent(3.80f), 50);
  CHECK_EQ(battery_percent(3.40f), 0);    // where the knob switches itself off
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

static void test_favorites() {
  CHECK_STR(favorite_name("a|b c|d", 0).c_str(), "a");
  CHECK_STR(favorite_name("a|b c|d", 1).c_str(), "b c");
  CHECK_STR(favorite_name("a|b c|d", 2).c_str(), "d");
  CHECK_STR(favorite_name("a|b c|d", 3).c_str(), "");
  CHECK_STR(favorite_name("a||d", 1).c_str(), "");
  CHECK_STR(favorite_name("a||d", 2).c_str(), "d");
  CHECK_STR(favorite_name("a", -1).c_str(), "");
  // On or near the highlighted row: that row. Further off: the row tapped.
  CHECK_EQ(favorite_row(176, 3, 3), 3);
  CHECK_EQ(favorite_row(206, 3, 4), 3);
  CHECK_EQ(favorite_row(146, 3, 2), 3);
  CHECK_EQ(favorite_row(222, 3, 4), 4);
  CHECK_EQ(favorite_row(130, 3, 2), 2);
}

static void test_battery_meter() {
  BatteryMeter m;
  CHECK_EQ(m.percent(), -1);  // no reading yet
  m.add(4.66f, 1);
  CHECK_EQ(m.percent(), 101);  // USB shows at once
  for (int i = 0; i < 10; i++) m.add(4.66f, 1);
  // Unplugged: unknown until 4 readings agree, with no charger readings in it.
  float v = m.add(4.20f, 0);
  CHECK_EQ(v < 4.21f, true);
  CHECK_EQ(m.percent(), -1);
  m.add(4.18f, 0);
  m.add(4.19f, 0);
  CHECK_EQ(m.percent(), -1);
  m.add(4.20f, 0);
  CHECK_EQ(m.settled, true);
  CHECK_EQ(m.percent() >= 98, true);
  // Climbing readings never show as a percentage on the way.
  BatteryMeter c;
  for (float x : {3.30f, 3.45f, 3.60f, 3.75f, 3.90f, 4.05f}) {
    c.add(x, 0);
    CHECK_EQ(c.percent(), -1);
  }
  for (int i = 0; i < 3; i++) c.add(4.10f, 0);
  CHECK_EQ(c.settled, true);
  // Readings that never agree settle after a minute; NaN is skipped.
  BatteryMeter j;
  for (int i = 0; i < 11; i++) j.add(i % 2 ? 3.6f : 3.9f, 0);
  j.add(NAN, 0);
  CHECK_EQ(j.settled, false);
  j.add(3.6f, 0);
  CHECK_EQ(j.settled, true);
  // Stays right over a long run.
  for (int i = 0; i < 20000; i++) j.add(3.85f, 0);
  CHECK_EQ(j.settled, true);
  CHECK_EQ(j.percent() >= 61 && j.percent() <= 62, true);
}

static void test_sleep_and_low_battery() {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  // Sleep after choices.
  CHECK_EQ(sleep_after_seconds(SLEEP_DEFAULT), 3600);
  CHECK_EQ(sleep_after_seconds(4), 0);
  CHECK_EQ(sleep_after_seconds(-1), 3600);
  CHECK_EQ(sleep_after_seconds(9), 3600);
  CHECK_STR(sleep_after_label(3), "1 hour");
  CHECK_STR(sleep_after_label(4), "Never");
  CHECK_STR(sleep_after_label(SLEEP_DEFAULT_1_0), "15 min");
  CHECK_EQ(sleep_after_next(4, 1), 0);
  CHECK_EQ(sleep_after_next(0, -1), 4);
  {  // SleepWatch: battery only, after the idle time, not in the first minute.
    const uint32_t MIN = 60000, H = 60 * MIN;
    CHECK_EQ(SleepWatch().due(false, 0, 15 * MIN, 1, 0, 80), true);
    CHECK_EQ(SleepWatch().due(false, 0, 15 * MIN - 1, 1, 0, 80), false);
    CHECK_EQ(SleepWatch().due(false, 0, 15 * MIN, 1, 1, 101), false);  // on USB
    CHECK_EQ(SleepWatch().due(false, 0, 15 * MIN, 1, -1, -1), false);  // not known yet
    CHECK_EQ(SleepWatch().due(false, 0, 20 * H, 4, 0, 80), false);     // Never
    CHECK_EQ(SleepWatch().due(false, 0, 59000, 0, 0, 80), false);
    // Runs every second from `from`; when it first says sleep, in minutes.
    auto run = [&](int idx, uint32_t music_until, int pct, uint32_t low_from, uint32_t low_to) {
      SleepWatch w;
      for (uint32_t t = 0; t < 12 * H; t += 1000)
        if (w.due(t < music_until, 0, t, idx, 0, t >= low_from && t < low_to ? pct : 80)) return (int) (t / MIN);
      return -1;
    };
    CHECK_EQ(run(3, 0, 80, 0, 0), 60);             // no music
    CHECK_EQ(run(3, 2 * H, 80, 0, 0), 179);        // an hour after it stops
    CHECK_EQ(run(0, 2 * H, 80, 0, 0), 124);        // 5 min after it stops
    CHECK_EQ(run(3, 12 * H, 80, 0, 0), 240);       // left on overnight: 4 h
    CHECK_EQ(run(3, 3 * H + 30 * MIN, 80, 0, 0), 240);
    CHECK_EQ(run(4, 12 * H, 10, 0, 12 * H), -1);   // Never stays never
    CHECK_EQ(run(3, 12 * H, 19, 0, 12 * H), 15);   // low battery: 15 min
    CHECK_EQ(run(0, 12 * H, 19, 0, 12 * H), 5);    // or sooner if chosen
    CHECK_EQ(run(3, 12 * H, 19, 2 * H, 12 * H), 123);       // turns low while playing
    CHECK_EQ(run(3, 2 * H, 19, H, H + 2 * MIN), 179);       // a dip doesn't count
    CHECK_EQ(run(3, 12 * H, 20, 0, 12 * H), 240);           // 20% is not low
    // A turn starts the 4 hours again.
    SleepWatch w;
    CHECK_EQ(w.due(true, 3 * H, 6 * H, 3, 0, 80), false);
    CHECK_EQ(w.due(true, 3 * H, 7 * H, 3, 0, 80), true);
    // Home Assistant away for a moment mid-song: not asleep at once.
    SleepWatch v;
    CHECK_EQ(v.due(true, 0, 2 * H, 3, 0, 80), false);
    CHECK_EQ(v.due(false, 0, 2 * H + MIN, 3, 0, 80), false);
  }
  // battery_check.
  int low = 0;
  bool warned = false;
  CHECK_EQ(battery_check(3.80f, 0, low, warned), (int) BATT_OK);
  CHECK_EQ(battery_check(3.59f, 0, low, warned), (int) BATT_WARN);
  CHECK_EQ(battery_check(3.55f, 0, low, warned), (int) BATT_OK);  // warns once
  CHECK_EQ(battery_check(3.39f, 0, low, warned), (int) BATT_OK);  // one low reading
  CHECK_EQ(battery_check(3.41f, 0, low, warned), (int) BATT_OK);  // back over: count resets
  CHECK_EQ(low, 0);
  for (int i = 1; i < EMPTY_READINGS; i++)
    CHECK_EQ(battery_check(3.39f, 0, low, warned), (int) BATT_OK);
  CHECK_EQ(battery_check(3.35f, 0, low, warned), (int) BATT_EMPTY);
  CHECK_EQ(battery_check(3.20f, 1, low, warned), (int) BATT_OK);  // USB: never empty
  CHECK_EQ(low, 0);
  CHECK_EQ(warned, false);  // plugged in: warn again next time
  CHECK_EQ(battery_check(3.20f, -1, low, warned), (int) BATT_OK);  // USB unknown
  CHECK_EQ(battery_check(nan, 0, low, warned), (int) BATT_OK);
  CHECK_EQ(battery_check(3.58f, 0, low, warned), (int) BATT_WARN);
  // empty_wake_action.
  CHECK_EQ(empty_wake_action(-1, 3.5f), -1);
  CHECK_EQ(empty_wake_action(0, nan), -1);
  CHECK_EQ(empty_wake_action(1, 3.2f), 0);
  CHECK_EQ(empty_wake_action(0, 3.70f), 0);
  CHECK_EQ(empty_wake_action(0, 3.69f), 1);
}

static void test_idle_and_swipes() {
  // Main screen: big art after 15 s only with music and a picture, the
  // clock after 45 s either way.
  CHECK_EQ(idle_view(0, 14000, true, 15000, 45000), 0);
  CHECK_EQ(idle_view(0, 15001, true, 15000, 45000), 8);
  CHECK_EQ(idle_view(0, 44000, false, 15000, 45000), 0);
  CHECK_EQ(idle_view(0, 45001, false, 15000, 45000), 3);
  CHECK_EQ(idle_view(0, 45001, true, 15000, 45000), 3);
  CHECK_EQ(idle_view(8, 30000, true, 15000, 45000), 8);
  CHECK_EQ(idle_view(8, 30000, false, 15000, 45000), 8);  // paused: stays
  CHECK_EQ(idle_view(8, 45001, true, 15000, 45000), 3);
  for (int m : {1, 2, 3, 4, 5, 6, 7}) CHECK_EQ(idle_view(m, 99999, true, 15000, 45000), m);
  CHECK_EQ(swipe_target(0, 6, 1), 1);
  CHECK_EQ(swipe_target(5, 6, 1), 0);
  CHECK_EQ(swipe_target(0, 6, -1), 5);
  CHECK_EQ(swipe_target(0, 0, 1), 0);
  CHECK_EQ(queue_swipe(1, 1), 2);
  CHECK_EQ(queue_swipe(1, -1), 0);
  CHECK_EQ(queue_swipe(4, 1), 4);
  CHECK_EQ(queue_swipe(-4, -1), -4);
}

static void test_taps() {
  // A second tap while a slow speaker starts asks for play again, not pause.
  CHECK_EQ((int) tap_wants_play(false, false), 1);
  CHECK_EQ((int) tap_wants_play(true, false), 0);
  CHECK_EQ((int) tap_wants_play(false, true), 1);
  CHECK_EQ((int) tap_wants_play(true, true), 1);  // paused a moment ago: play again
  CHECK_EQ((int) overlay_shown(true, true, false), 0);
  CHECK_EQ((int) overlay_shown(false, true, false), 1);
  CHECK_EQ((int) overlay_shown(false, false, false), 0);
  CHECK_EQ((int) overlay_shown(true, true, true), 1);
  CHECK_EQ(favorite_index("a|bb|c", "a"), 0);
  CHECK_EQ(favorite_index("a|bb|c", "bb"), 1);
  CHECK_EQ(favorite_index("a|bb|c", "c"), 2);
  CHECK_EQ(favorite_index("a|bb|c", "b"), -1);
  CHECK_EQ(favorite_index("", "a"), -1);
  CHECK_EQ(favorite_index("a|b", ""), -1);
}

static void test_shrink() {
  static uint16_t big[360 * 360], small[172 * 172 + 1];
  // One colour stays that colour, and nothing is written past the end.
  for (uint16_t c : {0x0000, 0xFFFF, 0xF800, 0x07E0, 0x001F, 0x8410}) {
    for (auto &p : big) p = c;
    small[172 * 172] = 0x1234;
    shrink_rgb565(big, 360, 360, 360, small, 172);
    bool same = true;
    for (int i = 0; i < 172 * 172; i++) same = same && small[i] == c;
    CHECK_EQ((int) same, 1);
    CHECK_EQ((int) small[172 * 172], 0x1234);
  }
  // Left half black, right half white: still so.
  for (int i = 0; i < 360 * 360; i++) big[i] = i % 360 < 180 ? 0 : 0xFFFF;
  shrink_rgb565(big, 360, 360, 360, small, 172);
  CHECK_EQ((int) small[85], 0);
  CHECK_EQ((int) small[86], 0xFFFF);
  CHECK_EQ((int) small[171 * 172 + 171], 0xFFFF);
  // Averages, with a padded row (stride 3).
  uint16_t in[] = {0x0000, 0xF800, 0x07E0, 0x0000, 0xF800, 0x07E0}, out[1];
  shrink_rgb565(in, 2, 2, 3, out, 1);
  CHECK_EQ((int) out[0], 16 << 11);
}

static void test_center() {
  // A wide picture (stride 5) lands in the middle, on black.
  uint16_t in[] = {1, 2, 3, 4, 9, 5, 6, 7, 8, 9}, out[17];
  for (auto &p : out) p = 0xFFFF;
  center_rgb565(in, 4, 2, 5, out, 4);
  const uint16_t wide[] = {0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0, 0xFFFF};
  for (int i = 0; i < 17; i++) CHECK_EQ((int) out[i], (int) wide[i]);
  // A tall one, and an odd gap.
  uint16_t tall[] = {1, 2, 3};
  center_rgb565(tall, 1, 3, 1, out, 3);
  const uint16_t t[] = {0, 1, 0, 0, 2, 0, 0, 3, 0};
  for (int i = 0; i < 9; i++) CHECK_EQ((int) out[i], (int) t[i]);
  // A square one is copied as it is.
  center_rgb565(wide, 4, 4, 4, out, 4);
  for (int i = 0; i < 16; i++) CHECK_EQ((int) out[i], (int) wide[i]);
}

static void test_move_watch() {
  MoveWatch m;
  CHECK_EQ((int) m.arrived(0, true, 100), 0);  // nothing asked
  m.asked(2, 1000);
  CHECK_EQ((int) m.arrived(1, true, 1500), 0);   // the old speaker
  CHECK_EQ((int) m.arrived(2, false, 1600), 0);  // selected, no music yet
  CHECK_EQ((int) m.arrived(2, true, 5000), 1);
  CHECK_EQ((int) m.arrived(2, true, 5100), 0);   // only once
  m.asked(2, 1000);  // refused: music there much later isn't this move
  CHECK_EQ((int) m.arrived(2, true, 1000 + MOVE_WATCH_MS + 1), 0);
  CHECK_EQ(m.to, -1);
}

static void test_vibration_strength() {
  // Light is what 0.11 and 0.12 had.
  CHECK_EQ(vibe_code(VIBE_DIAL, 0), buzz_code(false, 1, false));
  CHECK_EQ(vibe_code(VIBE_PLAY, 0), buzz_code(false, 1, false));
  CHECK_EQ(vibe_code(VIBE_SKIP, 0), buzz_code(false, 1, true));
  CHECK_EQ(vibe_code(VIBE_HOLD, 0), buzz_code(true, 6, false));
  // Medium: the dial stays light, taps are a thump. Strong: a full one.
  CHECK_EQ(vibe_code(VIBE_DIAL, 1), vibe_code(VIBE_DIAL, 0));
  CHECK_EQ(vibe_code(VIBE_PLAY, 1), buzz_code(true, 8, false));
  CHECK_EQ(vibe_code(VIBE_PLAY, 2), buzz_code(true, 7, false));
  CHECK_EQ(vibe_code(VIBE_HOLD, 2), buzz_code(true, 14, false));
  for (int s = 0; s < STRENGTHS; s++) {
    for (int a : {VIBE_DIAL, VIBE_PLAY, VIBE_SKIP, VIBE_SWIPE, VIBE_HOLD}) {
      uint32_t c = vibe_code(a, s);
      CHECK_EQ((int) (c != 0 && c != BUZZ_STANDBY), 1);
      CHECK_EQ((int) ((c & BUZZ_TWICE) != 0), (int) (a == VIBE_SKIP));
      CHECK_EQ((int) (((c >> 16) & 0xFF) <= 0x89), 1);  // never over 2.9 V
    }
  }
}

static void test_covers() {
  CHECK_EQ(art_key("/api/media_player_proxy/media_player.a?token=x&cache=1a2b"), std::string("1a2b"));
  CHECK_EQ(art_key("/api/media_player_proxy/media_player.b?token=y&cache=1a2b&z=1"), std::string("1a2b"));
  CHECK_EQ(art_key("/local/a.jpg"), std::string("/local/a.jpg"));
  CHECK_EQ(art_key("/p?cache="), std::string("/p?cache="));
  CHECK_EQ(art_key(""), std::string(""));
  static uint16_t px[172 * 172];
  for (auto &p : px) p = 0xFFFF;
  round_corners(px, 172, 14);
  for (int i : {0, 171, 171 * 172, 171 * 172 + 171}) CHECK_EQ((int) px[i], 0);
  CHECK_EQ((int) px[86], 0xFFFF);             // middle of the top edge
  CHECK_EQ((int) px[14 * 172 + 14], 0xFFFF);  // inside the curve
  CHECK_EQ((int) px[86 * 172], 0xFFFF);
  bool even = true;
  for (int y = 0; y < 172; y++)
    for (int x = 0; x < 172; x++)
      even = even && px[y * 172 + x] == px[y * 172 + 171 - x] && px[y * 172 + x] == px[(171 - y) * 172 + x];
  CHECK_EQ((int) even, 1);
}

static void test_roam_watch() {
  RoamWatch r;
  uint32_t ms = 0;
  // A start on the access point used last: one look if it's weak.
  auto starts = [&](float rssi, int n, int busy) {
    RoamWatch s;
    int looks = 0;
    for (int i = 0; i < n; i++) looks += s.update(rssi, i < busy, ms += 5000);
    return looks;
  };
  CHECK_EQ(starts(-85, 1, 0), 0);    // one reading can be off
  CHECK_EQ(starts(-85, 2, 0), 1);
  CHECK_EQ(starts(-85, 500, 0), 1);  // a weak spot: only once
  CHECK_EQ(starts(-85, 20, 20), 0);  // not while it is being used
  CHECK_EQ(starts(-85, 21, 20), 1);  // but right after
  CHECK_EQ(starts(-60, 500, 0), 0);
  auto run = [&](float rssi, int n, bool busy = false) {
    int looks = 0;
    for (int i = 0; i < n; i++) looks += r.update(rssi, busy, ms += 5000);
    return looks;
  };
  CHECK_EQ(run(-60, 20), 0);
  CHECK_EQ(run(-70, 20), 0);         // weaker, but good enough
  CHECK_EQ(run(-84, 200), 2);        // carried away: on the way, and there
  CHECK_EQ(run(-84, 1), 0);
  r.reset();
  CHECK_EQ(run(-82, 500), 0);        // always weak here: never
  CHECK_EQ(run(-95, 1), 0);          // one bad reading is not a move
  CHECK_EQ(run(-82, 20), 0);
  r.reset();
  run(-65, 10);
  CHECK_EQ(run(-85, 20, true), 0);   // not while it is being used
  CHECK_EQ(run(-85, 1), 1);          // but right after
  CHECK_EQ((int) r.update(NAN, false, ms), 0);
  CHECK_EQ((int) r.update(-127, false, ms), 0);
}

static void test_wifi_log() {
  WifiLog l;
  CHECK_EQ(std::string(l.text), std::string(""));
  l.add(940, "on");
  l.add(1290, "failed: not found (201)");
  l.add(12500, "address");
  CHECK_EQ(std::string(l.text), std::string("0.9 on, 1.2 failed: not found (201), 12.5 address"));
  l.begin(500000);  // lost: counts from there
  l.add(500000, "lost: signal lost (200)");
  l.add(503100, "address");
  CHECK_EQ(std::string(l.text), std::string("0.0 lost: signal lost (200), 3.1 address"));
  for (int i = 0; i < 100; i++) l.add(504000 + i * 1000, "failed: password check timed out (15)");
  CHECK_EQ((int) (l.len == strlen(l.text) && l.len <= 240), 1);
  CHECK_EQ(std::string(l.text).substr(l.len - 5), std::string(", ..."));
  l.begin(0);
  l.add(0, std::string(300, 'x').c_str());  // too long: cut, not overrun
  CHECK_EQ((int) (l.len == strlen(l.text) && l.len < 64), 1);
  CHECK_EQ(std::string(wifi_reason(201)), std::string("not found"));
  CHECK_EQ(std::string(wifi_reason(999)), std::string("other"));
}

static void test_wake_show() {
  // A usual wake: Home Assistant at 1.3 s, the status at 1.9 s.
  WakeShow w;
  CHECK_EQ((int) w.step(0, true, true), 0);  // not begun
  w.begin(600);
  uint32_t t = 600;
  float house = 0;
  for (; t < 1300; t += 33) CHECK_EQ((int) w.step(t, false, false), 1);
  CHECK_EQ((int) (w.head > 100 && w.head < 200), 1);
  CHECK_EQ((int) (w.house < 0.42f), 1);
  for (; t < 1900; t += 33) {
    CHECK_EQ((int) w.step(t, true, false), 1);
    CHECK_EQ((int) (w.house >= house && w.span() < 350), 1);  // grows, still open
    house = w.house;
  }
  uint32_t came = t;
  while (w.step(t, true, true)) t += 33;
  CHECK_EQ((int) (t - came <= 150), 1);
  CHECK_EQ((int) w.connected, 1);
  CHECK_EQ((int) w.span(), 360);
  CHECK_EQ((int) w.step(t + 33, true, true), 0);  // stays over

  // Home Assistant is there but the blueprint never answers.
  w.begin(600);
  for (t = 600; w.step(t, t >= 1300, false); t += 33) {}
  CHECK_EQ((int) (t >= 2800 && t <= 3000), 1);
  CHECK_EQ((int) w.connected, 0);

  // No Home Assistant: says why, then gives up.
  w.begin(600);
  CHECK_EQ((int) w.message(3900, false)[0], 0);
  CHECK_EQ((int) (std::string(w.message(4000, false)) == "Looking for Wi-Fi"), 1);
  CHECK_EQ((int) (std::string(w.message(5000, true)) == "Waiting for Home Assistant"), 1);
  for (t = 600; w.step(t, false, false); t += 33) CHECK_EQ((int) (w.head >= 0 && w.head < 720), 1);
  CHECK_EQ((int) (t >= 10000 && t < 10040), 1);
  CHECK_EQ((int) w.connected, 0);
  CHECK_EQ((int) w.message(t, false)[0], 0);

  // A long stall doesn't make the light jump.
  w.begin(600);
  w.step(700, false, false);
  float h = w.head;
  w.step(2700, false, false);
  CHECK_EQ((int) (w.head - h < 30), 1);

  // Half the pictures while Home Assistant connects, all of them otherwise.
  w.begin(600);
  w.step(800, false, false);
  CHECK_EQ((int) w.skip(833, false, false), 0);
  CHECK_EQ((int) w.skip(833, true, false), 1);
  CHECK_EQ((int) w.skip(866, true, false), 0);
  CHECK_EQ((int) w.skip(833, true, true), 0);
  w.step(833, true, true);
  CHECK_EQ((int) w.skip(866, true, true), 0);
  w.on = false;
  CHECK_EQ((int) w.skip(834, true, false), 0);

  // Turns are kept, up to 5 clicks.
  w.turn(3);
  w.turn(9);
  CHECK_EQ(w.steps, 5);
  w.turn(-20);
  CHECK_EQ(w.steps, -5);
  w.begin(0);
  CHECK_EQ(w.steps, 0);
}

static void test_address_suspect() {
  CHECK_EQ((int) address_suspect(true, false, 1200, 0, 9200), 1);
  CHECK_EQ((int) address_suspect(true, false, 1200, 0, 9100), 0);     // give it time
  CHECK_EQ((int) address_suspect(true, false, 1200, 2400, 90000), 0);  // it answered
  CHECK_EQ((int) address_suspect(true, true, 1200, 0, 90000), 0);     // once
  CHECK_EQ((int) address_suspect(false, false, 1200, 0, 90000), 0);   // just given
  CHECK_EQ((int) address_suspect(true, false, 0, 0, 90000), 0);       // no Wi-Fi yet
}

static void test_sleep_now() {
  CHECK_EQ((int) (sleep_now_blocked(0, false, false) == nullptr), 1);
  CHECK_EQ((int) (sleep_now_blocked(1, false, false) != nullptr), 1);
  CHECK_EQ((int) (sleep_now_blocked(-1, false, false) != nullptr), 1);
  CHECK_EQ((int) (sleep_now_blocked(0, true, false) != nullptr), 1);
  CHECK_EQ((int) (sleep_now_blocked(0, false, true) != nullptr), 1);
  CHECK_EQ((int) sleep_now_due(0, 0, 900000), 0);         // never asked
  CHECK_EQ((int) sleep_now_due(10001, 5000, 11000), 0);   // the message first
  CHECK_EQ((int) sleep_now_due(10001, 5000, 11600), 1);
  CHECK_EQ((int) sleep_now_due(10001, 10500, 60000), 0);  // used meanwhile
  CHECK_EQ((int) sleep_now_cancelled(10001, 10500), 1);
  CHECK_EQ((int) sleep_now_cancelled(10001, 5000), 0);
  CHECK_EQ((int) sleep_now_cancelled(0, 10500), 0);
  CHECK_EQ((int) sleep_now_due(4294967001u, 4294960000u, 1500), 1);  // the clock wraps
}

int main() {
  test_wifi_log();
  test_wake_show();
  test_address_suspect();
  test_sleep_now();
  test_roam_watch();
  test_vibration_strength();
  test_center();
  test_move_watch();
  test_covers();
  test_idle_and_swipes();
  test_shrink();
  test_taps();
  test_favorites();
  test_battery_meter();
  test_sleep_and_low_battery();
  test_turn_volume();
  test_wave();
  test_display_settings();
  test_battery_icon();
  test_gestures();
  test_tap_zones();
  test_top_swipes();
  test_cards();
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
