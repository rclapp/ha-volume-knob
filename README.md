# Rotary volume knob for Home Assistant

> [!WARNING]
> **Draft.** The blueprint is tested on Home Assistant's automation engine,
> but it has not yet run with the knob hardware. The ESPHome config and the
> buying guide come next, once the knob is set up and working.

Turn a round-screen ESP32-S3 rotary knob into a volume remote for your
speakers and speaker groups: WiiM, Alexa (Echo), Sonos, Cast or any other
Home Assistant media player.

- **Turn** to step the volume. For a speaker group, each speaker steps by the
  same amount, so the balance between them is kept. A group-wide volume
  change, for example through Spotify, would set every speaker to one level.
- **Long press** to move to the next speaker or group.
- **Press** to play or pause.
- **On the touch screen:** swipe left or right to change speaker or group,
  tap the album art to play or pause, tap to skip back or forward, or pick a
  speaker or group from a list.
- **The screen** shows the selected speaker or group, its volume, and the
  song and album art from your now-playing player (for example Spotify).

## Install

### 1. Create a helper

The blueprint remembers the selected speaker in a Text helper.

[![Open your Home Assistant instance and show your helper entities.](https://my.home-assistant.io/badges/helpers.svg)](https://my.home-assistant.io/redirect/helpers/)

Choose **Create helper → Text**, name it for example `Knob target`, and set
**Maximum length** to `255`.

### 2. Import the blueprint

[![Open your Home Assistant instance and show the blueprint import dialog with a specific blueprint pre-filled.](https://my.home-assistant.io/badges/blueprint_import.svg)](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fgithub.com%2Frclapp%2Fha-volume-knob%2Fblob%2Fmain%2Fblueprints%2Fautomation%2Fvolume_knob.yaml)

Or import it by hand: **Settings → Automations & scenes → Blueprints →
Import blueprint**, with this URL:

```text
https://github.com/rclapp/ha-volume-knob/blob/main/blueprints/automation/volume_knob.yaml
```

### 3. Create the automation

[![Open your Home Assistant instance and show your blueprints.](https://my.home-assistant.io/badges/blueprints.svg)](https://my.home-assistant.io/redirect/blueprints/)

Open **Rotary volume knob (draft)** and choose:

| Setting | What to pick |
| --- | --- |
| Knob | Your knob's ESPHome device. |
| Speakers and groups | The players to control, in the order a long press steps through them. |
| Current target helper | The Text helper from step 1. |
| Now playing player | The player whose song is shown, for example your Spotify player. |
| Now playing source | **Always the player above** (default); **Follow the selected speaker**: what the selected speaker or group is playing, else the player above if it is playing; or **Whatever is playing**: the player above if it plays, else any speaker, group member or volume override that does. The last two pick up Amazon Music on an Echo, or any source on a WiiM, with no other setup. |
| Volume per click | 2% by default. |
| Volume overrides | Optional. Set a speaker's volume through another entity, for example a WiiM's Alexa entity through its WiiM entity, which responds faster. |
| Knob ESPHome name | Optional. The knob's ESPHome name, to send status to its screen. |

### Alexa speaker groups

For an Alexa speaker group, the blueprint reads the group's speakers from its
`speaker_group_members` attribute, so it can step each one. That attribute
and the volume of idle Echos come from two Alexa Media Player changes, not
yet released:
[alexa_media_player#3886](https://github.com/alandtse/alexa_media_player/pull/3886)
and
[alexa_media_player#3887](https://github.com/alandtse/alexa_media_player/pull/3887).
Until then, an Alexa group is treated as one speaker.

## How the knob talks to Home Assistant

The knob fires an `esphome.volume_knob` event for each input. Home Assistant
adds the knob's `device_id`, which the blueprint uses to ignore other knobs.

| `action` | Other data | What the blueprint does |
| --- | --- | --- |
| `rotate` | `steps`: clicks, negative to turn down | Steps the volume. |
| `press`, `play_pause` | | Play or pause. |
| `next_track` | | Next track. |
| `previous_track` | | Previous track. |
| `long_press`, `next_target` | | Next speaker or group. |
| `previous_target` | | Previous speaker or group. |
| `select_target` | `index`: position in the list, from 0 | That speaker or group. |

The dial sends `rotate`. It has no push button, so the touch screen sends
the rest: a tap is `press` and holding for 0.6 s `long_press`; swipes send
`next_target` and `previous_target`, and taps on the left and right edges
`previous_track` and `next_track`. Later firmware adds `play_pause` for a
tap on the album art and `select_target` for a pick from the list. Double
tap is kept free for a later use.

The knob adds up its detents and sends at most one `rotate` event about
every 200 ms, with the total in `steps`. The blueprint keeps a short queue
and drops turns that arrive while the speakers are still changing, so the
volume never keeps moving after you stop turning. An Echo group can take
over a second per change, and replaying every detent would lag far behind.

In ESPHome, for example:

```yaml
- homeassistant.event:
    event: esphome.volume_knob
    data:
      action: rotate
      steps: !lambda "return id(pending_steps);"
```

When the knob's ESPHome name is set, the blueprint calls the knob's
`esphome.<name>_show_status` action after every change, with:

| Field | Meaning |
| --- | --- |
| `target_name` | Name of the selected speaker or group. |
| `target_index`, `target_count` | Its position in the list, from 0. |
| `target_names` | Every speaker and group in the list, in order, separated by `\|`. |
| `volume` | Volume from 0 to 100, the average for a group, or -1 if unknown. |
| `playing` | Whether the now-playing player is playing. |
| `title`, `artist` | The current song. |
| `art_path` | Album art path on Home Assistant, to add to its URL. |

## Development

See the [development plan](docs/DEVELOPMENT_PLAN.md) for the hardware notes,
the phases still to come, and what this project learned from others.

## Tests

The tests run the blueprint on Home Assistant's own automation engine:

```bash
pip install -r requirements-test.txt
pytest
```

## License

MIT
