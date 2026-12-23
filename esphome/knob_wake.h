#pragma once
// Draws the wake-up screen (knob::WakeShow in knob_logic.h): a comet of light
// around the edge and a house that grows as the ring closes. Only the parts
// that move are redrawn: a whole screen takes far too long while connecting.
#include <lvgl.h>
#include <cmath>
#include "knob_logic.h"

namespace knob_wake {

inline knob::WakeShow show;
inline lv_color_t color;
inline float house_drawn = 0;

constexpr int MID = 180, RING = 170;

inline lv_point_t at(const lv_area_t &c, float deg) {
  float r = (deg - 90) * (float) M_PI / 180.0f;
  return {(int32_t) lroundf(c.x1 + MID + RING * cosf(r)), (int32_t) lroundf(c.y1 + MID + RING * sinf(r))};
}

inline void arc(lv_layer_t *layer, const lv_area_t &c, int from, int to, int width, lv_color_t col, bool round) {
  lv_draw_arc_dsc_t d;
  lv_draw_arc_dsc_init(&d);
  d.center.x = c.x1 + MID;
  d.center.y = c.y1 + MID;
  d.radius = RING + width / 2;
  d.width = width;
  d.color = col;
  d.rounded = round;
  if (to - from >= 360) {
    d.start_angle = 0;
    d.end_angle = 360;
  } else {
    d.start_angle = ((from - 90) % 360 + 360) % 360;
    d.end_angle = ((to - 90) % 360 + 360) % 360;
  }
  lv_draw_arc(layer, &d);
}

inline void box(lv_layer_t *layer, float x1, float y1, float x2, float y2, int radius, lv_color_t col,
                lv_opa_t opa = LV_OPA_COVER) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = col;
  d.bg_opa = opa;
  d.radius = radius;
  lv_area_t a = {(int32_t) lroundf(x1), (int32_t) lroundf(y1), (int32_t) lroundf(x2) - 1, (int32_t) lroundf(y2) - 1};
  lv_draw_rect(layer, &d, &a);
}

inline void line(lv_layer_t *layer, float x1, float y1, float x2, float y2, float width, lv_color_t col) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = col;
  d.width = width < 1 ? 1 : (int32_t) lroundf(width);
  d.round_start = d.round_end = 1;
  d.p1.x = (lv_value_precise_t) x1;
  d.p1.y = (lv_value_precise_t) y1;
  d.p2.x = (lv_value_precise_t) x2;
  d.p2.y = (lv_value_precise_t) y2;
  lv_draw_line(layer, &d);
}

// s: 1 is 86 px wide.
inline void house(lv_layer_t *layer, float x, float y, float s, lv_color_t col) {
  lv_draw_triangle_dsc_t t;
  lv_draw_triangle_dsc_init(&t);
  t.color = col;
  t.opa = LV_OPA_COVER;
  t.p[0].x = (lv_value_precise_t) x;
  t.p[0].y = (lv_value_precise_t) (y - 41 * s);
  t.p[1].x = (lv_value_precise_t) (x - 41 * s);
  t.p[1].y = (lv_value_precise_t) (y - 3 * s);
  t.p[2].x = (lv_value_precise_t) (x + 41 * s);
  t.p[2].y = (lv_value_precise_t) (y - 3 * s);
  lv_draw_triangle(layer, &t);
  line(layer, x, y - 40 * s, x - 40 * s, y - 3 * s, 6 * s, col);
  line(layer, x, y - 40 * s, x + 40 * s, y - 3 * s, 6 * s, col);
  box(layer, x - 43 * s, y - 5 * s, x + 43 * s, y + 41 * s, (int) (9 * s), col);
  box(layer, x - 43 * s, y - 3 * s, x + 43 * s, y + 15 * s, 0, col);  // square under the eaves
  lv_color_t k = lv_color_black();
  line(layer, x, y + 36 * s, x, y - 8 * s, 5 * s, k);
  line(layer, x, y + 24 * s, x - 17 * s, y + 9 * s, 5 * s, k);
  line(layer, x, y + 14 * s, x + 17 * s, y - 1 * s, 5 * s, k);
  const float dots[3][2] = {{0, -11}, {-19, 7}, {19, -3}};
  for (auto &p : dots)
    box(layer, x + (p[0] - 8) * s, y + (p[1] - 8) * s, x + (p[0] + 8) * s, y + (p[1] + 8) * s, LV_RADIUS_CIRCLE, k);
}

inline void draw(lv_event_t *e) {
  if (!show.on) return;
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t c;
  lv_obj_get_coords((lv_obj_t *) lv_event_get_target(e), &c);
  lv_color_t rest = lv_color_hex(0x1C1C1C);
  int tail_end = (int) (show.head - show.tail), head = (int) show.head;
  arc(layer, c, 0, 360, 6, rest, false);
  if (show.closing_ms != 0) {
    arc(layer, c, tail_end, tail_end + (int) show.span(), 12, color, true);
  } else {
    // Brighter and wider towards the head.
    constexpr int N = 18;
    int len = head - tail_end;
    for (int i = 0; i < N; i++) {
      int a = tail_end + len * i / N, b = tail_end + len * (i + 1) / N + 1;
      if (b - a < 2) continue;
      float f = (i + 1.0f) / N;
      arc(layer, c, a, b, 6 + 2 * (int) (3 * f + 0.5f),
          lv_color_mix(color, rest, (uint8_t) (255 * show.bright * f * sqrtf(f))), false);
    }
    lv_point_t p = at(c, show.head);
    box(layer, p.x - 14, p.y - 14, p.x + 14, p.y + 14, LV_RADIUS_CIRCLE, color, (lv_opa_t) (56 * show.bright));
    box(layer, p.x - 7, p.y - 7, p.x + 7, p.y + 7, LV_RADIUS_CIRCLE,
        lv_color_mix(lv_color_white(), rest, (uint8_t) (255 * show.bright)));
  }
  house(layer, c.x1 + MID, c.y1 + MID, show.house, lv_color_mix(color, lv_color_black(), (uint8_t) (255 * show.glow)));
}

// Redraw a stretch of the ring, 15 degrees at a time.
inline void dirty_arc(lv_obj_t *o, const lv_area_t &c, float from, float to, int around) {
  for (float a = from; a < to; a += 15) {
    lv_point_t p = at(c, a), q = at(c, a + 15 < to ? a + 15 : to);
    lv_area_t r = {LV_MIN(p.x, q.x) - around, LV_MIN(p.y, q.y) - around, LV_MAX(p.x, q.x) + around,
                   LV_MAX(p.y, q.y) + around};
    lv_obj_invalidate_area(o, &r);
  }
}

// The next picture. False once the show is over.
inline bool tick(lv_obj_t *o, uint32_t now, bool ha, bool ready) {
  float old_tail = show.head - show.tail, old_head = show.head, old_span = show.span();
  bool was_closing = show.closing_ms != 0;
  bool on = show.step(now, ha, ready);
  if (!on) return false;
  lv_area_t c;
  lv_obj_get_coords(o, &c);
  if (show.closing_ms == 0) {
    dirty_arc(o, c, old_tail - 2, old_head, 10);
    dirty_arc(o, c, old_head - 1, show.head + 1, 16);
  } else if (!was_closing) {
    lv_obj_invalidate(o);
  } else if (show.span() != old_span) {  // only its end moves
    dirty_arc(o, c, old_tail + old_span - 8, old_tail + show.span() + 8, 10);
  }
  float s = LV_MAX(house_drawn, show.house);
  if (!was_closing || house_drawn != show.house) {
    int h = (int) (46 * s) + 3;
    lv_area_t r = {c.x1 + MID - h, c.y1 + MID - h, c.x1 + MID + h, c.y1 + MID + h};
    lv_obj_invalidate_area(o, &r);
  }
  house_drawn = show.house;
  return true;
}

}  // namespace knob_wake
