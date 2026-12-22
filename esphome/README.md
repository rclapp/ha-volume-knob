# Knob firmware (ESPHome)

| File | What it is |
| --- | --- |
| `volume-knob.yaml` | The firmware. Shared: no secrets in it. |
| `knob_logic.h` | Pure logic (gestures, battery, settings layout, colors), unit-tested in `../tests/native`. |
| `knob_dial.h` | Counts the dial's clicks on a 1 ms timer. |
| `knob_touch.h` | Reads the touch chip and plays vibrations in a task of its own. |
| `knob_art.h` | Keeps the last few album covers in memory. |
| `knob_sleep.h` | Deep sleep, and waking on a turn, a touch or USB power. |
| `knob_net.h` | The address of the connected Home Assistant, for album art. |
| `knob_theme.h` | The accent color as an LVGL color. |
| `knob_wifi.h` | Switches Wi-Fi power saving at run time. |
| `volume-knob-hwcheck.yaml` | A test build that shows every input on screen, for checking a new knob. |

If you might want the factory firmware back, back it up before the first install: see
[Backing up and restoring](../docs/RESTORE.md).

## Install the prebuilt firmware

GitHub builds the firmware on every push to `main` and publishes it on the
project site, where knobs and the Install button get it:

- `firmware/volume-knob.manifest.json`: the version and checksum. Standard
  knobs check it every 6 hours, and Home Assistant offers the update.
- `firmware/volume-knob.factory.bin`: for the first install over USB.
- `firmware/volume-knob.ota.bin`: the same firmware for updates.

- `firmware/second-chip.manifest.json` and `.bin`: the program that puts the
  [second chip](../docs/BATTERY.md) to sleep, from `../second-chip/sleep.yaml`.

To ship an update, bump `project: version` in `volume-knob.yaml`; knobs
only offer an update when the version changes. The
[**Latest knob firmware**](https://github.com/rclapp/ha-volume-knob/releases/tag/firmware-latest)
release also has both configs' files, including the hardware check.

For your own encryption key, see
[Extra secure setup](../docs/SECURITY.md#extra-secure-setup).

## Build it yourself

```bash
pip install esphome==2026.12.1
esphome compile esphome/volume-knob.yaml
```

The first build downloads the toolchain and takes several minutes; later
builds take about a minute. Settings you may want to change, as
substitutions in your own config or with `-s` on the command line:

| Substitution | Default | Meaning |
| --- | --- | --- |
| `ha_url` | empty (automatic) | Where the knob fetches album art. Empty means the connected Home Assistant on port 8123. |
| `art_timeout` | `15` | Seconds idle before the album art fills the screen, while music plays. |
| `clock_timeout` | `45` | Seconds idle before the clock shows. |
| `menu_timeout` | `15` | Seconds before Favorites and settings close. |
| `author` | `Ryan Clapp` | Shown on the About screen. |

For a knob of your own, keep keys out of the shared file: put them in
`secrets.yaml` and a `*.local.yaml` that includes `volume-knob.yaml` (both
git-ignored). [Security](../docs/SECURITY.md#building-from-source) has an
example. Then:

```bash
esphome -s ha_url http://192.168.1.10:8123 run esphome/my-knob.local.yaml
```

`run` builds and uploads over Wi-Fi (about 20 s), or over USB if the knob
is plugged in.

## Hardware check build

`volume-knob-hwcheck.yaml` shows the dial count, touch position, battery
voltage and colour test arcs, so each part of a new knob can be checked
before the real firmware. Flash `volume-knob-hwcheck.factory.bin` the same
way.

| On the screen | Try | Expect |
| --- | --- | --- |
| Coloured arcs | Look | Red top left, green top right, blue at the bottom. |
| White ring | Look | An even circle just inside the edge. |
| Dial | Turn one click each way | The number changes by 1 per click, up clockwise. |
| Touch | Touch the four edges and the centre | x and y run 0 to 359, left to right and top to bottom. |
| Tap me | Tap it | The count goes up. |
| Battery | Unplug, then plug in | About 3.6 to 4.2 V on battery; (USB) on USB. |
| Backlight | Change its brightness in Home Assistant | The screen dims and brightens. |
