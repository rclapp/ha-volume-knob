# Rotary volume knob for Home Assistant

A $49 round-screen ESP32-S3 knob, turned into a volume remote for your
speakers and speaker groups: WiiM, Alexa (Echo), Sonos, Cast or any other
Home Assistant media player. It shows what's playing, with album art, and
an idle clock when nothing is.

**[Install it from your browser →](https://rclapp.github.io/ha-volume-knob/#try-it)** ·
[How it was built](https://rclapp.github.io/ha-volume-knob/) ·
[What's new](CHANGELOG.md)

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
  skip. Each gives a light tick (two for a skip).
- **Tap the speaker's name** and turn the dial to pick a speaker or group;
  stop on one to select it. Or **swipe** left or right for the next one.
- **Hold** to move the music to it (with a click): Spotify moves to the
  speaker, and other music on a WiiM is added to another WiiM. The knob
  says what happened, for example "Moved to Echo Studio".
- **Tap the bar under the album art** (or the song's title) to pick a spot
  in the song: turn to 1:30, stop, and it plays from there.
- **Hold the clock** for a sleep timer: the music fades out and stops.
- **Swipe up** for Favorites: your own list, then your Spotify playlists.
  Turn or drag to choose, tap to play it on the selected speaker, swipe
  down to go back.
- **Swipe down** for settings: brightness, vibration (strength, and on or
  off for each action), display & power (clock face, when the screen turns
  off, dim at night, when the knob sleeps, power saver), sleep timer, accent
  color (a touch color ring), and About.
- **Leave it alone** and the album art fills the screen, then a clock, then
  the screen turns off. On battery the knob then goes to sleep; a turn or a
  touch wakes it.
- **Battery** shows at the top of the screen, and in Home Assistant.
  Plugging in gives two light ticks and "Charging".
- **The screen** shows the selected speaker, its volume while you turn, and
  the song, artist and album art from whatever is playing: Spotify, Amazon
  Music on an Echo, or any source on a WiiM.

## What you need

| | |
| --- | --- |
| **The knob** | GUITION **JC3636K518C-I-YR1** (with built-in battery), sold on AliExpress as "1.85-inch knob screen ESP32-S3 development board", about $49 delivered to the US (December 2026). The same board is sold as the Waveshare ESP32-S3-Knob-Touch-LCD-1.8. |
| **A cable** | USB-A to USB-C, for the first install. Cables with USB-C on both ends often don't work with this knob. |
| **A computer** | With Chrome or Edge, for the first install over USB. |
| **Home Assistant** | 2025.4 or later, with the ESPHome integration. No add-ons needed. |
| **Speakers** | Any `media_player` that supports setting the volume. Alexa speaker groups need [Alexa Media Player](https://github.com/alandtse/alexa_media_player). |

See [How it works](docs/HOW_IT_WORKS.md) for the details, and its
**Limits** section before you buy.

## Two chips, one USB port

The knob has **two separate chips** behind its one USB-C port, and **which
way up you plug the cable in decides which chip the computer talks to**.
That's how the board is built, not a fault:

| Chip | What it does | How it's updated |
| --- | --- | --- |
| **ESP32-S3** | Everything you see: screen, dial, touch, Wi-Fi | USB the first time, then over Wi-Fi |
| **ESP32** | The factory Bluetooth audio, unused here | Only over USB, with the plug the other way up |

The [install page](https://rclapp.github.io/ha-volume-knob/#try-it) checks
which chip it's connected to and tells you when to turn the plug over.

> [!IMPORTANT]
> **On battery? Put the second chip to sleep too.** As shipped it never
> stops running, so even a sleeping knob lasts only about a night. The main
> chip can't switch it off, so it's a one-time step over USB, with the plug
> the other way up. It's step 2 on the install page. On USB power you can
> skip it. See [Battery life](docs/BATTERY.md) for what we measured.

## Install

### 1. Flash the knob

1. Plug the knob into a computer and open the
   [**install page**](https://rclapp.github.io/ha-volume-knob/#try-it) in
   Chrome or Edge.
2. Click **Install the knob** and pick its port. If the plug is the wrong way
   up, the page says so: turn it over and click again.
3. When asked, pick your Wi-Fi network and enter its password; it goes
   straight to the knob.
4. Home Assistant offers to add **Volume Knob** under **Settings → Devices
   & services**. Add it.
5. Using it on battery? Turn the plug over and do step 2 on the page, **Put
   the second chip to sleep**.

> [!NOTE]
> **Might you want the factory firmware back one day?** Then back up first:
> nobody publishes a copy to download. It takes a few minutes with a command
> line tool; see [Backing up and restoring](docs/RESTORE.md). Installing
> can't brick the knob either way.

(Prefer a file? `volume-knob.factory.bin` is at
`https://rclapp.github.io/ha-volume-knob/firmware/volume-knob.factory.bin`,
for [ESPHome Web](https://web.esphome.io) or esptool.)

### 2. Updates

New versions appear in Home Assistant as an update for the knob
(**Settings → System → Updates**, or on the knob's device page). Click
**Install**: the knob downloads the firmware from this project over HTTPS,
checks it, and restarts. No USB, no ESPHome Builder.

**Update the blueprint too** when the [release notes](CHANGELOG.md) say so:
**Settings → Automations & scenes → Blueprints → Rotary volume knob → ⋮ →
Re-import blueprint**. Your settings are kept.

**Stable or beta:** the knob gets finished releases by default. To try new
features first, set **Update channel** to **Beta** on the knob's device page
(firmware 1.1 and later). Betas pass the automatic tests but may not have run on
many knobs. To go back, choose **Stable** and press **Install channel version**:
Home Assistant doesn't offer it itself, because it's older. When a beta's notes
say the blueprint changed, import it from the
[beta branch](https://github.com/rclapp/ha-volume-knob/blob/beta/blueprints/automation/volume_knob.yaml).

Nothing on your network can upload firmware to the knob; it only installs
this project's releases. Want Home Assistant's connection to the knob
encrypted with your own key too? See
[Extra secure setup](docs/SECURITY.md#extra-secure-setup) (optional).

Album art needs no setup: the knob downloads it from the Home Assistant
it's connected to. If yours uses a port other than 8123, set **Home
Assistant URL for album art** in the automation.

To move the knob to a new Wi-Fi network, see
[Changing Wi-Fi](docs/SECURITY.md#changing-wi-fi): tap the knob to allow it,
then set it up from your phone or Home Assistant over Bluetooth.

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
| Speakers and groups | The players to control, in the order a swipe steps through them. |
| Current target helper | The Text helper from step 3. |
| Now playing player | The player whose song is shown, for example your Spotify player. |
| Now playing source | **Always the player above** (default); **Follow the selected speaker**; or **Whatever is playing**, which picks up Amazon Music on an Echo or any source on a WiiM with no other setup. |
| Volume per click | 2% by default. Echos always move one of their 30 levels per click, like a press of their own volume button (see [Echo volume](#echo-volume)). |
| Favorites | **My list, then my Spotify playlists** (default), or **Only my list**. Spotify's playlists come from the Now playing player when it's Spotify. |
| My favorites | Optional. Your own favorites, shown first: each a `name` and what to `play`, either a Spotify link, a script (it gets `speaker` and `speakers`), or other media the speaker can play. For example `[{name: Morning jazz, play: "spotify:playlist:37i9dQZF1DXbITWG1ZJKYt"}, {name: Radio, play: script.my_radio}]`. |
| Spotify volume | On by default. When Spotify is playing on the selected speaker, the knob turns Spotify's volume, as the Spotify app does: quicker on an Echo than through Alexa. |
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

To try all three before they're released, install
[this test build](https://github.com/rclapp/alexa_media_player/releases/tag/v5.27.0-knob.1)
(Alexa Media Player 5.27.0 plus the three changes) with HACS:

1. In HACS, choose **⋮ → Custom repositories** and add
   `https://github.com/rclapp/alexa_media_player` with the type
   **Integration**. If you already have Alexa Media Player, leave it as it
   is: this installs over it and keeps your settings.
2. Open the one from `rclapp` and choose **Download**. Under **Need a
   different version?** pick `v5.27.0-knob.1`. (The main branch, which HACS
   may offer first, can't be installed.)
3. Restart Home Assistant.

An official update removes the three changes again, so skip those until the
changes are part of one. To go back, choose **Redownload** on the official
Alexa Media Player in HACS and restart. Don't choose **Remove** on either
one: they share a folder, so that deletes both.

A **volume override** in the blueprint is a good alternative for an Echo
that's paired with a WiiM: map the Alexa entity to the WiiM entity and the
volume goes through the WiiM, which responds in about 30 ms.

### Echo volume

How Echos handle volume, and what the blueprint does about it:

- **30 levels.** Each press of an Echo's volume button moves 1/30, about
  3.33% (measured on an Echo Dot and an Echo Studio: 23%, 27%, 30%, 33%).
  Voice uses 0 to 10. Home Assistant can set any percentage, but you hear
  the Echo's own levels, so 2% clicks fell between them: some did nothing
  and others jumped. On an Echo, or an Alexa group, each click of the knob
  is now one of those levels, snapped to them. The dial has 30 clicks per
  turn, so a full turn goes from 0 to 100%. WiiMs and other speakers keep
  the Volume per click setting.
- **Through Amazon.** Alexa Media Player sends every volume change through
  Amazon's servers, so you hear it 1 to 2 seconds later. The knob's ring
  moves at once.
- **Spotify is quicker.** When Spotify is playing on the Echo, the knob
  turns Spotify's volume instead (the Spotify volume setting), the way the
  Spotify app does, and in the same Echo levels.
- **Groups.** An Alexa group has no volume of its own: each Echo in it is
  set, one after another. Echos in a stereo pair or group move together.
- **WiiMs with Alexa built in** have an Alexa entity too. Add a volume
  override (Alexa entity to WiiM entity) for every one that's in a group
  on the knob, so its volume goes straight to the WiiM.

## Documentation

- [How it works](docs/HOW_IT_WORKS.md): the parts, the event protocol, the
  screens, requirements and limits.
- [Security](docs/SECURITY.md): what the knob exposes and how to lock it
  down.
- [What's new](CHANGELOG.md): the changes in each release.
- [Battery life](docs/BATTERY.md): our tests, and putting the second chip
  to sleep.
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
