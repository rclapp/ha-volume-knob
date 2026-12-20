#pragma once
// The accent colour as an LVGL colour. The maths is in knob_logic.h.
#include <lvgl.h>
#include "knob_logic.h"

inline lv_color_t knob_accent(int hue) { return lv_color_hex(knob::accent_rgb(hue)); }
