# Knob firmware (ESPHome)

> [!WARNING]
> **Draft.** Stage 2: the controls work through Home Assistant, with a
> plain text screen.

## Stage 2: controls

`volume-knob.yaml` fires `esphome.volume_knob` events for the blueprint
(see the event table in the [main README](../README.md)) and shows what the
blueprint sends back. Install it like the hardware check below, with
`volume-knob.factory.bin`, or update a knob already on Wi-Fi with
`volume-knob.ota.bin` from its web page.

| Do | Sends |
| --- | --- |
| Turn the dial | `rotate`, the clicks added up, about every 200 ms |
| Tap the middle | `press` (play or pause) |
| Double tap | `double_press` (next track) |
| Hold for 0.6 s | `long_press` (next speaker or group), with a click from the vibration motor |
| Swipe left / right | `next_target` / `previous_target` |
| Tap the left / right edge | `previous_track` / `next_track` |

The bottom line of the screen shows the last event sent, for testing.

## Stage 1: hardware check

`volume-knob-hwcheck.yaml` is a test build. It shows every input on the
knob's screen, so each pin can be confirmed before the real firmware.

### Flash it

You need a computer with Chrome or Edge and a USB-A to USB-C cable.

1. Download `volume-knob-hwcheck.factory.bin` from the
   **Latest knob firmware** pre-release on the repo's **Releases** page.
   GitHub builds it automatically from `main`.
2. Open [ESPHome Web](https://web.esphome.io) and plug in the knob.
3. Click **Connect** and pick the knob's port. It must say **ESP32-S3**. If
   it says ESP32, unplug, flip the USB-C plug over and try again.
4. Click **Install**, choose the downloaded `.bin` file, and wait for it to
   finish. This replaces the factory firmware.
5. When asked, choose your Wi-Fi network and enter its password. It goes
   straight to the knob, nowhere else. If the prompt doesn't appear, join
   the knob's **Volume Knob Setup** Wi-Fi network from a phone instead and
   pick your network there.
6. Home Assistant should then offer to add **Volume Knob** under
   **Settings → Devices & services**.

If **Connect** finds nothing, hold the knob's boot button (if it has one)
while plugging it in, then try again.

### What to check

| On the screen | Try | Expect |
| --- | --- | --- |
| Coloured arcs | Look | Red top left, green top right, blue at the bottom. Wrong colours or positions mean a display setting to fix. |
| White ring | Look | An even circle just inside the edge, not cut off on one side. |
| Dial | Turn one click each way | The number changes by 1 per click (note if it is 2 or 4), up clockwise. The yellow arc follows. |
| Touch | Touch the four edges and the centre | The numbers run 0 to 359: left to right for the first, top to bottom for the second. Note any that are swapped or reversed. |
| Tap me | Tap it | The count goes up. |
| Button | Press the dial down, and any button on the case | Note whether anything says pressed. |
| Battery | Unplug, then plug in | Without USB about 3.6 to 4.2 V; with USB it shows (USB). |
| Backlight | In Home Assistant, change the Backlight brightness | The screen dims and brightens. |
| IP address | After Wi-Fi setup | The knob's address on your network. |

Report what you see, with a photo of the screen if anything looks off.

### Later updates

Once the knob is on Wi-Fi, a new build can be uploaded from the knob's own
web page: open its IP address in a browser, use **OTA Update**, and choose
the `.ota.bin` file from the same release.
