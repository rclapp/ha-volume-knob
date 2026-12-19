# Development plan

Status, December 2026: the Home Assistant blueprint is a tested draft. The
knob firmware (ESPHome) starts when the hardware arrives.

## Hardware

GUITION JC3636K518C-I-YR1, the same board as the Waveshare
ESP32-S3-Knob-Touch-LCD-1.8, with a built-in LiPo battery.

| Part | Connection | Notes |
| --- | --- | --- |
| Main chip | ESP32-S3, 8 MB PSRAM, 16 MB flash | Runs the knob. |
| Second chip | ESP32 | Drives the unused DAC. Flipping the USB-C plug switches which chip the computer sees; use a USB-A to USB-C cable. |
| Display | ST77916, 360 × 360, QSPI: CS 14, CLK 13, D0–D3 15–18, RST 21 | Some sources call it SH8601, after the driver code Waveshare's demo uses, but the startup commands are the ST77916's. |
| Backlight | GPIO 47, PWM | 0 = off. |
| Touch | CST816, I²C SDA 11, SCL 12, INT 9, RST 10, address 0x15 | One finger: taps and swipes. |
| Encoder | A 8, B 7 | Also wake pins from deep sleep. |
| Battery voltage | GPIO 1 (ADC1 channel 0), 1:2 divider | Reads the system rail; over about 4.35 V means USB is connected. |

## Phases

1. **Blueprint.** Done as a draft: volume per speaker, groups stepped
   speaker by speaker, target selection, playback, screen status.
2. **ESPHome basics.** Display, backlight, encoder, touch, Wi-Fi and the
   Home Assistant API. Confirm the pins above on the real board.
3. **Knob events.** Send `esphome.volume_knob` events as the README
   describes, with detents added up and sent about every 200 ms. Add the
   `show_status` action for the screen.
4. **Screen.** Volume arc, speaker or group name, song, album art, swipe
   and tap areas, skip buttons, and the speaker list.
5. **Battery and power.** Battery level, screen timeout, deep sleep and low
   battery protection (see below).
6. **Test on hardware.** Every control, each speaker type, an Alexa group,
   battery life, and wake from sleep. Then drop the draft label.
7. **Publish.** Make the repo public, write the buying and setup guide, and
   post it to the Home Assistant community's Blueprints Exchange.

## Learnings from Rotary Remote

Rotary Remote is another project on the same Waveshare knob: custom ESP-IDF
firmware by Lutz that controls a Loewe amplifier, miniDSP, LG TV and WiiM
directly, without Home Assistant. Its documentation (V0.91, December 2026)
has no code license, so only its ideas are used here, not its code. Credit
it in the published guide.

### Volume

- **Never replay a backlog of detents.** It keeps one volume command
  queued and drops extra detents. Here, the knob adds up detents and sends
  one turn about every 200 ms, and the blueprint runs one turn with one
  waiting and drops the rest. Done in the blueprint; the knob side is
  phase 3.
- **Show the volume the speakers report,** not a guess. The screen's volume
  comes from Home Assistant after each change.

### Touch and encoder

- **Swipes:** at least 25 px of movement, with one direction clearly
  stronger than the other.
- **Page swipes only in the bottom band** of the screen (from about y = 236
  of 360), so swipes don't clash with buttons.
- **The first touch only wakes the screen.** It must not also press a
  button. The same goes for the first detent after a wake.
- **Encoder:** read both edges of A and B; it works while the screen is off.

### Battery and power

The knob has a built-in battery, so this matters.

| State | When | What is on |
| --- | --- | --- |
| Active | In use | Screen, full speed. |
| Screen off | After 60 s idle | Backlight 0, Wi-Fi and Home Assistant stay connected, so the first turn works at once. |
| Deep sleep | After 1 hour idle, on battery only | Everything off. Encoder (7, 8) and touch (9) wake it; it then takes a few seconds to reconnect, and the first detent may be lost. |

- **Battery level** from the system voltage, not a charge counter. Its
  breakpoints: 3.30 V = 0%, 3.50 V = 5%, 3.65 V = 15%, 3.75 V = 35%,
  3.85 V = 60%, 4.00 V = 85%, 4.20 V = 100%. Average several readings.
  Show "charging" rather than a percentage while on USB.
- **Low battery protection:** warn at 3.6 V, go to deep sleep at 3.4 V (two
  readings in a row) or at once at 3.3 V, and stay asleep until the battery
  recovers to 3.7 V or USB is connected. This is software protection only;
  the battery's own protection circuit is still needed.
- **Check before relying on it:** the charging chip and its current are not
  documented. Measure the real battery life with the final firmware.

### Brightness

- **Follow the sun:** about 10% at night up to 60% in full daylight, from
  Home Assistant's `sun.sun` elevation:
  `brightness = 10 + 50 × clamp((elevation + 6) / 66, 0, 1)` percent.
  The knob reads the elevation from Home Assistant, so no clock or location
  code is needed on the knob.

### Case

- Rotary Remote's documentation includes a 3D-printable battery base, 66 mm
  across, screwed under the knob. Ours has its battery built in, so a stand
  or wall mount is more likely to be useful.
