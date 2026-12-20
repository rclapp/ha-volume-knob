#pragma once
// Accent colour: one hue, at fixed saturation and brightness so text stays
// readable on black. Hue 37 gives the original amber (#FFB547).
#include <cmath>
#include <lvgl.h>

inline int knob_wrap_hue(int h) { return ((h % 360) + 360) % 360; }

inline lv_color_t knob_accent(int hue) {
  return lv_color_hsv_to_rgb((uint16_t) knob_wrap_hue(hue), 72, 100);
}

inline const char *knob_hue_name(int hue) {
  int h = knob_wrap_hue(hue);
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
// clockwise, like the ring is drawn.
inline int knob_touch_hue(int x, int y) {
  float a = atan2f((float) (x - 180), (float) (180 - y)) * 180.0f / (float) M_PI;
  return knob_wrap_hue((int) lroundf(a));
}

inline int knob_touch_radius(int x, int y) {
  return (int) sqrtf((float) ((x - 180) * (x - 180) + (y - 180) * (y - 180)));
}
