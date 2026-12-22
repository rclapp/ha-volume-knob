# Backing up, restoring and recovering the knob

Short version: **if you might want the factory firmware back, back it up
before you install this project.** It takes a few minutes, and there's no
download to fall back on. Don't worry about bricking it: the ESP32-S3's bootloader is in read-only
memory, so no firmware you install can stop it from accepting a new one.

## What this project changes

The knob has two chips:

| Chip | Does | This project |
| --- | --- | --- |
| ESP32-S3 (16 MB flash) | The screen, dial, touch, Wi-Fi: everything you see | **Replaced** with this project's firmware |
| ESP32 (4 MB flash) | The factory firmware's Bluetooth audio ("TAIJI_KNOB_AUDIO") and DAC | **Not touched**, unless you [put it to sleep](BATTERY.md#put-the-second-chip-to-sleep) to save battery |

The USB-C port connects to one chip or the other depending on which way
round the plug is: flipping it switches chips. Every command below must
talk to the **ESP32-S3**. ESPHome Web and esptool both tell you which chip
they found; if it says ESP32 rather than ESP32-S3, unplug, flip the plug
and try again.

## You need

- A USB-A to USB-C cable (USB-C to USB-C cables often don't work with the
  orientation switch).
- Python 3 and esptool, Espressif's flashing tool:

  ```bash
  pip install esptool
  ```

- The port name: on a Mac something like `/dev/cu.usbmodem1101`, on Windows
  `COM5`, on Linux `/dev/ttyACM0`. Check you have the right chip:

  ```bash
  esptool --port /dev/cu.usbmodem1101 chip_id
  ```

  It must report **ESP32-S3**.

## 1. Back up the factory firmware (before installing)

Read the whole 16 MB flash into a file:

```bash
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --baud 921600 \
  read_flash 0 0x1000000 knob-factory-esp32s3.bin
```

It takes about two to four minutes. Keep the file somewhere safe: it's the
exact factory image (app, settings and all), and there's no official
download of GUITION's factory firmware to fall back on. If 921600 baud
fails, use 460800 or 115200.

The second chip has its own backup, which you need before putting it to
sleep: see [Battery life](BATTERY.md#put-the-second-chip-to-sleep).

## 2. Go back to the factory firmware

With your backup:

```bash
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --baud 921600 \
  write_flash 0x0 knob-factory-esp32s3.bin
```

Then turn the knob off and on with the side switch. You're back to exactly
what it shipped with: the factory menus, its "My-Ap" setup hotspot, and
its web page.

Then tidy up Home Assistant: delete the **Volume Knob** device under
**Settings → Devices & services → ESPHome**, and the automation and Text
helper you made for it.

### Without a backup

There's no public download of GUITION's own factory firmware (as of
December 2026). Two options:

- **Waveshare's demo firmware.** Waveshare sells the same board as the
  ESP32-S3-Knob-Touch-LCD-1.8 and publishes its factory demo:
  [ESP32-S3-Knob-Touch-LCD-1.8-BIN.zip](https://files.waveshare.com/wiki/ESP32-S3-Knob-Touch-LCD-1.8/ESP32-S3-Knob-Touch-LCD-1.8-BIN.zip),
  with instructions on
  [Waveshare's wiki](https://www.waveshare.com/wiki/ESP32-S3-Knob-Touch-LCD-1.8).
  Flash only the ESP32-S3 file from it (your second chip still has its
  factory firmware). It is Waveshare's demo, not GUITION's firmware, so the
  menus differ; it is the closest thing available.
- **Ask the seller.** AliExpress sellers of the JC3636K518C can often send
  the factory image; GUITION also publishes its board documents.

## 3. Recover a knob that won't start

If the screen stays dark or the knob keeps restarting after an install:

1. **Is it just the screen?** Check Home Assistant: if the knob's sensors
   are updating, it's running. Touch or turn to wake it, or turn its
   Backlight on from Home Assistant.
2. **Force download mode.** Turn the knob off with the side switch, hold
   the **BOOT** button, plug in USB (or switch it on), then let go. The
   knob's screen stays dark in this mode; that's expected.
3. **Install again.** Use [ESPHome Web](https://web.esphome.io) with
   `volume-knob.factory.bin`, your factory backup with esptool (section 2),
   or wipe it first:

   ```bash
   esptool --chip esp32s3 --port /dev/cu.usbmodem1101 erase_flash
   ```

   then install. `erase_flash` removes everything on the ESP32-S3,
   including Wi-Fi details and settings.
4. **Port not found?** Flip the USB-C plug, try another cable (data, not
   charge-only), and on a Mac, if it still fails, install the CH34x driver
   linked from Waveshare's wiki.

## Start fresh with this project

To clear this project's saved settings (Wi-Fi, brightness, accent color,
clock face) without going back to the factory firmware, run `erase_flash`
as above and install `volume-knob.factory.bin` again from ESPHome Web. Its
**Prepare for first use** option does the same in the browser.

## If you installed the Alexa Media Player test build

To go back to the official Alexa Media Player, open the one from `alandtse`
in HACS, choose **⋮ → Redownload** (or **Download**), pick the latest
release and restart Home Assistant. Don't choose **Remove** on the test
build: the two share a folder.
