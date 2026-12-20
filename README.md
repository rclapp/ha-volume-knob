# Rotary volume knob for Home Assistant

A $49 round-screen ESP32-S3 knob, turned into a volume remote for your
speakers and speaker groups: WiiM, Alexa (Echo), Sonos, Cast or any other
Home Assistant media player. It shows what's playing, with album art, and
an idle clock when nothing is.

**[Read the story of how it was built →](https://rclapp.github.io/ha-volume-knob/)**

> **Focus:** built and tested with **Home Assistant**, **WiiM** and
> **Alexa (Echo)** speakers. Alexa isn't required: the knob controls Home
> Assistant media players, so any speaker Home Assistant can set the volume
> of should work (Sonos, Cast, Music Assistant and others are untested so
> far; reports welcome).

```mermaid
flowchart LR
  K["Knob<br/>ESPHome firmware"] -- "events: rotate, press, swipe..." --> B["Blueprint<br/>in Home Assistant"]
  B -- "show_status: speaker, volume, song, art" --> K
  B -- "volume_set, play/pause, skip" --> P["Media players<br/>WiiM, Echo, Spotify..."]
  P -- "state changes" --> B
```

- **Turn** to step the volume. For a speaker group, every speaker steps by
  the same amount, so the balance between them is kept.
- **Tap** the album art to play or pause; tap the left or right edge to
  skip.
- **Hold** to move to the next speaker or group (with a buzz), **swipe**
  left or right to step through them, or **swipe up** for the full list.
- **Swipe down** for settings: brightness, click on turn, clock face
  (analog or digital), Wi-Fi saver, accent color (a touch color ring), and
  About.
- **The screen** shows the selected speaker, its volume while you turn, and
  the song, artist and album art from whatever is playing: Spotify, Amazon
  Music on an Echo, or any source on a WiiM.

## What you need

| | |
| --- | --- |
| **The knob** | GUITION **JC3636K518C-I-YR1** (with built-in battery), sold on AliExpress as "1.85-inch knob screen ESP32-S3 development board", about $49 delivered to the US (December 2026). The same board is sold as the Waveshare ESP32-S3-Knob-Touch-LCD-1.8. |
| **A cable** | USB-A to USB-C, for the first install. |
| **A computer** | With Chrome or Edge, for the first install from [ESPHome Web](https://web.esphome.io). |
| **Home Assistant** | 2024.10 or later, with the ESPHome integration. The ESPHome Builder add-on is recommended, to adopt the knob with its own keys. |
| **Speakers** | Any `media_player` that supports setting the volume. Alexa speaker groups need [Alexa Media Player](https://github.com/alandtse/alexa_media_player). |

See [How it works](docs/HOW_IT_WORKS.md) for the details, and its
**Limits** section before you buy.

## Install

### 1. Flash the knob

> [!IMPORTANT]
> **Back up the factory firmware first.** It takes two minutes with
> esptool and is the only exact way back: see
> [Backing up and restoring](docs/RESTORE.md). The knob can't be bricked by
> this firmware, and it doesn't touch the knob's second (Bluetooth audio)
> chip.

1. Download `volume-knob.factory.bin` from the
   [**Latest knob firmware**](https://github.com/rclapp/ha-volume-knob/releases/tag/firmware-latest)
   release.
2. Open [ESPHome Web](https://web.esphome.io), plug in the knob, click
   **Connect** and pick its port. It must say **ESP32-S3**; if it says
   ESP32, unplug, flip the USB-C plug over and try again.
3. Click **Install**, choose the file, and wait. When asked, pick your Wi-Fi
   network and enter its password; it goes straight to the knob.
4. Home Assistant offers to add **Volume Knob** under **Settings → Devices
   & services**. Add it.

### 2. Adopt it (recommended)

> [!NOTE]
> Building firmware needs a lot of memory. On a Home Assistant with 2 GB
> of RAM (a Raspberry Pi 4 or Home Assistant Yellow with a 2 GB module,
> especially with other add-ons running), the build gets killed for lack
> of memory, and can take other add-ons down with it. There, build on a
> computer instead: see [Firmware](esphome/README.md#build-it-yourself).

In the **ESPHome Builder** add-on, the knob shows up with **Take control**
(older versions say **Adopt**). Adopting
it creates your own config that pulls this project's firmware and adds an
encryption key and update password unique to your knob. Install once from
there; after that, only your Home Assistant can talk to it or update it.
See [Security](docs/SECURITY.md).

If your album art doesn't show, set `ha_url` in your adopted config to your
Home Assistant's address, for example `http://192.168.1.10:8123`:

```yaml
substitutions:
  ha_url: http://192.168.1.10:8123
```

### 3. Create a helper

The blueprint remembers the selected speaker in a Text helper.

[![Open your Home Assistant instance and show your helper entities.](https://my.home-assistant.io/badges/helpers.svg)](https://my.home-assistant.io/redirect/helpers/)

Choose **Create helper → Text**, name it for example `Knob target`, and set
**Maximum length** to `255`.

### 4. Import the blueprint

[![Open your Home Assistant instance and show the blueprint import dialog with a specific blueprint pre-filled.](https://my.home-assistant.io/badges/blueprint_import.svg)](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fgithub.com%2Frclapp%2Fha-volume-knob%2Fblob%2Fmain%2Fblueprints%2Fautomation%2Fvolume_knob.yaml)

Or by hand: **Settings → Automations & scenes → Blueprints → Import
blueprint**, with this URL:

```text
https://github.com/rclapp/ha-volume-knob/blob/main/blueprints/automation/volume_knob.yaml
```

### 5. Create the automation

[![Open your Home Assistant instance and show your blueprints.](https://my.home-assistant.io/badges/blueprints.svg)](https://my.home-assistant.io/redirect/blueprints/)

Open **Rotary volume knob** and choose:

| Setting | What to pick |
| --- | --- |
| Knob | Your knob's ESPHome device. |
| Speakers and groups | The players to control, in the order a hold or swipe steps through them. |
| Current target helper | The Text helper from step 3. |
| Now playing player | The player whose song is shown, for example your Spotify player. |
| Now playing source | **Always the player above** (default); **Follow the selected speaker**; or **Whatever is playing**, which picks up Amazon Music on an Echo or any source on a WiiM with no other setup. |
| Volume per click | 2% by default. |
| Volume overrides | Optional. Set a speaker's volume through another entity, for example a WiiM's Alexa entity through its WiiM entity, which responds faster. |
| Knob ESPHome name | The knob's ESPHome name, usually `volume_knob`, so the screen gets its status. |

## Open pull requests this relies on

Nothing is required for WiiM or other Home Assistant media players. For
Alexa (Echo) speakers, three changes to
[Alexa Media Player](https://github.com/alandtse/alexa_media_player) are
**recommended**. They are open, not yet released (December 2026):

| PR | What it adds | Without it |
| --- | --- | --- |
| [#3886](https://github.com/alandtse/alexa_media_player/pull/3886) | `speaker_group_members` for Alexa speaker groups and pairs, even when idle | An Alexa group is one speaker: the volume is set group-wide, not stepped per speaker, and its balance isn't kept. |
| [#3887](https://github.com/alandtse/alexa_media_player/pull/3887) | Volumes of idle Echos | An idle Echo may have no volume, so it's skipped when turning and the screen shows `--`. |
| [#3888](https://github.com/alandtse/alexa_media_player/pull/3888) | Shows a volume set from Home Assistant at once | The screen catches up about 5 s after you turn, and quick turns step from the old level. |

To try all three before they're released, install Alexa Media Player from
the combined test branch
[`rclapp/alexa_media_player@test/knob-combined`](https://github.com/rclapp/alexa_media_player/tree/test/knob-combined)
(in HACS: add it as a custom repository and choose that branch), then
restart Home Assistant. To go back, redownload the released version in
HACS.

A **volume override** in the blueprint is a good alternative for an Echo
that's paired with a WiiM: map the Alexa entity to the WiiM entity and the
volume goes through the WiiM, which responds in about 30 ms.

## Documentation

- [How it works](docs/HOW_IT_WORKS.md): the parts, the event protocol, the
  screens, requirements and limits.
- [Security](docs/SECURITY.md): what the knob exposes and how to lock it
  down.
- [Backing up and restoring](docs/RESTORE.md): factory backup, going back,
  and recovering a knob that won't start.
- [Firmware](esphome/README.md): building, flashing and updating.
- [Development plan](docs/DEVELOPMENT_PLAN.md): hardware notes, stage
  results and what's next.
- [Code and security review, December 2026](docs/reviews/2026-12-20-review.md).
- [Contributing](CONTRIBUTING.md).

## Tests

```bash
pip install -r requirements-test.txt
pytest
```

This runs the blueprint on Home Assistant's own automation engine, and
builds and runs the firmware logic's C++ unit tests (gestures, battery,
settings layout, the color ring). GitHub runs them, and validates the
ESPHome configs, on every push and pull request.

## Credits

Built by Ryan Clapp with [Claude Code](https://claude.com/claude-code).
Ideas on volume handling, touch and battery from Lutz's Rotary Remote
project on the same knob (no code used). Fonts: Inter, and LVGL's built-in
Montserrat symbols.

## License

MIT
