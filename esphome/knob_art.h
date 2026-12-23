#pragma once
// The last few album covers, kept in memory: going back to a speaker, or to
// a song heard a moment ago, shows its cover at once instead of loading it
// again. Each is kept full screen (360 px) and as the smaller, rounded copy
// the main screen shows, so nothing is scaled or masked while drawing.
#include <esp_heap_caps.h>
#include <lvgl.h>
#include <string>
#include "knob_logic.h"

static constexpr int KNOB_BIG_ART = 360, KNOB_SMALL_ART = 172, KNOB_SMALL_RADIUS = 14;
static constexpr int KNOB_COVERS = 6;  // 312 KB each, in PSRAM

struct KnobCover {
  std::string key;  // knob::art_key; empty while unused
  uint32_t used = 0;
  uint16_t *big_px = nullptr, *small_px = nullptr;
  lv_image_dsc_t big = {}, small = {};
};
inline KnobCover knob_covers[KNOB_COVERS];
inline uint32_t knob_cover_clock = 0;

// The cover kept for this picture, or nullptr.
inline const KnobCover *knob_cover_find(const std::string &art_path) {
  if (art_path.empty()) return nullptr;
  const std::string key = knob::art_key(art_path);
  for (auto &c : knob_covers) {
    if (c.key != key) continue;
    c.used = ++knob_cover_clock;
    return &c;
  }
  return nullptr;
}

// Keep a loaded RGB565 picture, in place of the one unused the longest (never
// the one on screen: that was used last). Returns nullptr if it can't be kept.
inline const KnobCover *knob_cover_keep(const std::string &art_path, const lv_image_dsc_t *src) {
  if (art_path.empty() || src == nullptr || src->data == nullptr ||
      src->header.cf != LV_COLOR_FORMAT_RGB565 || src->header.w < 1 || src->header.h < 1 ||
      src->header.w > KNOB_BIG_ART || src->header.h > KNOB_BIG_ART)
    return nullptr;
  const std::string key = knob::art_key(art_path);
  const size_t big_size = KNOB_BIG_ART * KNOB_BIG_ART * sizeof(uint16_t);
  const size_t small_size = KNOB_SMALL_ART * KNOB_SMALL_ART * sizeof(uint16_t);
  KnobCover *slot = nullptr;
  for (auto &c : knob_covers)
    if (c.key == key) slot = &c;
  if (slot == nullptr) {
    for (auto &c : knob_covers) {
      if (c.big_px == nullptr) {
        auto *b = (uint16_t *) heap_caps_malloc(big_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        auto *s = (uint16_t *) heap_caps_malloc(small_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (b == nullptr || s == nullptr) {  // no room for more: reuse one
          heap_caps_free(b);
          heap_caps_free(s);
          continue;
        }
        c.big_px = b;
        c.small_px = s;
        slot = &c;
        break;
      }
      if (slot == nullptr || c.used < slot->used) slot = &c;
    }
  }
  if (slot == nullptr) return nullptr;
  // A picture that isn't square (a video's) arrives smaller one way.
  knob::center_rgb565((const uint16_t *) src->data, src->header.w, src->header.h,
                      src->header.stride / 2, slot->big_px, KNOB_BIG_ART);
  knob::shrink_rgb565(slot->big_px, KNOB_BIG_ART, KNOB_BIG_ART, KNOB_BIG_ART, slot->small_px,
                      KNOB_SMALL_ART);
  knob::round_corners(slot->small_px, KNOB_SMALL_ART, KNOB_SMALL_RADIUS);
  slot->big.header = slot->small.header = src->header;
  slot->big.header.w = slot->big.header.h = KNOB_BIG_ART;
  slot->big.header.stride = KNOB_BIG_ART * sizeof(uint16_t);
  slot->big.data_size = big_size;
  slot->big.data = (const uint8_t *) slot->big_px;
  slot->small.header.w = slot->small.header.h = KNOB_SMALL_ART;
  slot->small.header.stride = KNOB_SMALL_ART * sizeof(uint16_t);
  slot->small.data_size = small_size;
  slot->small.data = (const uint8_t *) slot->small_px;
  slot->key = key;
  slot->used = ++knob_cover_clock;
  return slot;
}
