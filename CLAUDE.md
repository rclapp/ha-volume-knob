# CLAUDE.md

Guidance for Claude Code (and humans) working on this repo.

## What this is

A volume remote for Home Assistant on a GUITION JC3636K518C-I-YR1 /
Waveshare ESP32-S3-Knob-Touch-LCD-1.8 round-screen rotary knob. Focus:
Home Assistant, WiiM and Alexa (Echo) speakers; it works with any Home
Assistant `media_player` that supports `volume_set`.

The knob knows nothing about speakers. **ESPHome firmware** reports
gestures as `esphome.volume_knob` events and draws what it's told; a **Home
Assistant blueprint** does all speaker logic and calls the knob's
`show_status` action. Keep it that way: speaker-specific behaviour belongs
in the blueprint, not the firmware.

## Layout

| Path | What |
| --- | --- |
| `esphome/volume-knob.yaml` | The firmware (ESPHome 2026.12, LVGL 9). Shared: no secrets. |
| `esphome/knob_logic.h` | Pure C++ logic (gestures, tap zones, settings rows, battery, colors). No ESPHome/LVGL calls. |
| `esphome/knob_*.h` (the rest) | Thin LVGL / ESP-IDF wrappers: dial, touch, art, sleep, network, theme, Wi-Fi. |
| `second-chip/` | The program that puts the board's second chip to sleep, its installer manifest, and a backup script. |
| `CHANGELOG.md` | What changed in each release. Say when the blueprint must be re-imported. |
| `esphome/volume-knob-hwcheck.yaml` | Hardware test build. |
| `blueprints/automation/volume_knob.yaml` | The blueprint. |
| `tests/test_volume_knob.py` | Blueprint tests on Home Assistant's real automation engine. |
| `tests/native/test_knob_logic.cpp` | C++ unit tests for `knob_logic.h`, built and run by `tests/test_firmware_logic.py`. |
| `site/index.html` | The project site and browser installer (static; deployed by `.github/workflows/pages.yml`). |
| `docs/` | How it works, security, restore, development plan, reviews. |

## Commands

```bash
# All tests (blueprint + firmware logic)
pip install -r requirements-test.txt
pytest -q

# Validate / build the firmware
pip install esphome==2026.12.1
esphome config esphome/volume-knob.yaml
esphome -s ha_url http://<ha-ip>:8123 compile esphome/volume-knob.yaml

# Upload to a knob with its own keys (git-ignored files)
esphome -s ha_url http://<ha-ip>:8123 upload esphome/<name>.local.yaml --device <knob-ip>
```

A first firmware build takes several minutes; later ones about a minute.
Upload over Wi-Fi takes about 20 s.

## Rules

- **Never commit secrets or home details.** Keys live in
  `esphome/secrets.yaml` and per-device configs in `esphome/*.local.yaml`,
  both git-ignored. Don't put a home's IP addresses in committed files;
  pass `ha_url` with `-s` or in a local config.
- **Keep the shared firmware secure:** no `web_server` OTA, no
  `platform: esphome` upload port, no hard-coded keys. Updates come only
  through the `http_request` updater from GitHub Pages, with
  `verify_ssl: true`. The ids `github_ota` and `github_update` are used by
  the extra-secure configs' `!remove`; don't rename them. See
  `docs/SECURITY.md`.
- **Every push to `main` that touches `esphome/` ships firmware** to the
  site; standard knobs offer it when `project: version` changes. Bump the
  version only for firmware you mean testers to install.
- **Test volume changes only on speakers with nothing playing.**
- **Give Home Assistant config as complete, paste-ready YAML,** not
  snippets.
- **Logic that can be pure C++ goes in `knob_logic.h` with a test.**
  Blueprint changes need a test in `tests/test_volume_knob.py`.
- **Bump `esphome.project.version`** in the firmware for every change
  flashed to a knob, and note notable changes in
  `docs/DEVELOPMENT_PLAN.md`.
- **Docs:** plain English, short sentences, tables for reference. Update
  `README.md` / `docs/HOW_IT_WORKS.md` when behaviour changes.

## ESPHome / LVGL gotchas (learned the hard way)

- `lv_obj_add_flag` / `lv_obj_remove_flag` work but warn as deprecated.
- Widget ids for most widgets (label, bar, switch, arc, obj) are
  `lv_obj_t *` already: use `id(x)` directly. Pages and rollers need
  `id(x)->obj`.
- Flex gaps (`pad_column`, `pad_row`) go inside `layout:`.
- `lv_line_create` is only compiled if a `line` widget exists in the YAML;
  the analog clock page has a hidden dummy line for this reason.
- Fonts default to 1 bpp (jagged): always set `bpp: 4`. Use
  `glyphsets: [GF_Latin_Core]`.
- The backlight must use `restore_mode: RESTORE_AND_ON`, or a restart while
  the screen sleeps leaves it dark.
- The dial is two pulse pins (GPIO 8 clockwise, 7 anticlockwise), not a
  quadrature encoder. There is no dial press. Count them with the 1 ms
  timer in `knob_dial.h` (2 ms steady filter against crosstalk), not with
  gpio binary_sensors: those are polled per main loop and miss pulses
  during screen redraws. Never use a GPIO interrupt there: installing the
  ISR service before the touch controller makes ESPHome skip the touch
  interrupt, and touch stops working.
- While turning, the knob shows turn_base + detents and ignores reported
  volumes until 2.5 s after the last detent; it sends `turn_base` and
  `turn_total` so the blueprint sets an exact level for a single speaker
  (Echos report late, and sometimes report the old volume again).
- Wi-Fi in the metal case is weak (about −80 dBm); ESPHome's native OTA
  works where web upload didn't.

## Home Assistant gotchas

- After pushing a blueprint change, GitHub's raw file cache can serve the
  old version for about 5 minutes: re-import after that.
- The blueprint runs `queued`, `max: 10`. A turn waits (up to 2 s) for the
  speakers to report the new volume, so the next turn starts from the real
  volume: Echos report about a second late, and turns from a stale volume
  were lost. The knob (0.11+) sends its next turn only after the last is
  confirmed, so turns don't pile up. Don't let refresh triggers flood the
  queue (position-only updates are filtered out).
- Alexa groups need Alexa Media Player PRs #3886/#3887/#3888 for
  per-speaker stepping and prompt volumes; see the README.
