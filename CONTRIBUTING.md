# Contributing

Thanks for looking. Feedback, bug reports and pull requests are all
welcome, especially from people with speakers or knobs this hasn't been
tried with.

## Useful right now

- **Try it with your speakers:** Sonos, Cast, Music Assistant, Denon/Marantz,
  Yamaha... and report what works.
- **Battery life:** measurements on the knob with the current firmware.
- **Other knobs:** the same idea on other round ESP32-S3 displays.
- **Stage 4 ideas:** screen timeout setting, deep sleep, brightness that
  follows the sun, a playback visualizer. See the
  [development plan](docs/DEVELOPMENT_PLAN.md).
- **Translations** of the on-screen text (needs a font with more glyphs).

## Reporting a bug

Open an issue with your Home Assistant and ESPHome versions, your speakers,
what you did and what happened. A trace of the automation (**Automations →
the knob automation → Traces**) and a photo of the screen help a lot.

Security problems: please report them privately (see
[Security](docs/SECURITY.md)).

## Making a change

1. Fork, and make a branch.
2. Blueprint changes need a test in `tests/test_volume_knob.py`. Firmware
   logic that can be pure C++ goes in `esphome/knob_logic.h` with a test in
   `tests/native/test_knob_logic.cpp`.
3. Run the tests:

   ```bash
   pip install -r requirements-test.txt
   pytest
   ```

4. If you changed the firmware, check it builds:

   ```bash
   pip install esphome==2026.12.1
   esphome compile esphome/volume-knob.yaml
   ```

   and, if you have the knob, that it works on it. Say what you tested in
   the pull request.
5. Open the pull request. CI runs the tests and validates the configs.

Keep changes focused, and keep secrets out of commits: use
`esphome/secrets.yaml` and a `*.local.yaml` config, both git-ignored.

## Style

- Plain, short comments that say why.
- On-screen text: short, sentence case, no jargon.
- Documentation: plain English, short sentences, tables for reference.
