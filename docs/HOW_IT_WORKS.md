# How it works

## The parts

```mermaid
flowchart LR
  subgraph Knob["Knob (ESPHome firmware)"]
    D[Dial] --> F[Gestures and screens]
    T[Touch screen] --> F
    F --> S[Screen: LVGL]
  end
  subgraph HA[Home Assistant]
    B[Blueprint automation]
    H[(Text helper:<br/>selected speaker)]
    M[Media players:<br/>WiiM, Echo, Spotify...]
  end
  F -- "esphome.volume_knob event" --> B
  B -- "show_status action" --> S
  B <--> H
  B -- "volume_set, play/pause, skip" --> M
  M -- "state changes" --> B
  S -. "album art over HTTP" .-> HA
```

There are three pieces, and the knob itself knows nothing about speakers:

1. **The firmware** (`esphome/volume-knob.yaml`) reads the dial and the
   touch screen, works out gestures, and fires one Home Assistant event per
   input. It draws whatever Home Assistant tells it to show.
2. **The blueprint** (`blueprints/automation/volume_knob.yaml`) receives the
   events, changes the speakers, remembers the selected speaker in a Text
   helper, and sends the knob its status after every change.
3. **Home Assistant's media players** do the work: any player that supports
   `media_player.volume_set` works.

## What happens when you turn the dial

```mermaid
sequenceDiagram
  autonumber
  actor You
  participant Knob as Knob (ESPHome)
  participant HA as Home Assistant<br/>blueprint automation
  participant Spk as Speakers<br/>(WiiM, Echo...)
  You->>Knob: turn 3 clicks
  Note over Knob: adds clicks up,<br/>sends at most every 200 ms
  Knob->>HA: event esphome.volume_knob<br/>action: rotate, steps: 3
  Note over HA: reads the selected speaker from the Text helper<br/>and, for a group, its member speakers
  HA->>Spk: media_player.volume_set<br/>(each speaker +6% from its own level)
  HA->>Knob: show_status(speaker, volume, song, art)
  Knob-->>You: volume number shows for 3 s
  Spk-->>HA: state changes (new volume, new song)
  HA->>Knob: show_status (refresh)
  opt album art changed
    Knob->>HA: GET art_path (media proxy)
    HA-->>Knob: JPEG
  end
```

And when the knob restarts or reconnects:

```mermaid
sequenceDiagram
  participant Knob as Knob (ESPHome)
  participant HA as Home Assistant
  Knob->>HA: connects (ESPHome API)
  Knob->>HA: event action: refresh
  HA->>Knob: show_status (speaker list, volume, song, art)
```

Keeping the speaker logic in Home Assistant means the knob never needs a
firmware update to support a new speaker, and the blueprint can be tested
on Home Assistant's own engine.

## The event protocol

The knob fires `esphome.volume_knob` with an `action`. Home Assistant adds
the knob's `device_id`, which the blueprint uses to ignore other knobs.

| `action` | Other data | Sent when | The blueprint |
| --- | --- | --- | --- |
| `rotate` | `steps`: clicks, negative to turn down | The dial turns (added up, at most every 200 ms) | Steps every speaker's volume |
| `press` | `want` (1.0+): `play`, `pause` or empty | Tap on the album art | Play or pause, as `want` says; empty or missing toggles |
| `next_track` / `previous_track` | | Tap on the right / left edge | Skip |
| `move_here` | | Hold 0.6 s (with a click), from 0.12 | Moves the music to the selected speaker, then answers with `show_message` |
| `long_press` | | Hold, before 0.12 | Next speaker or group |
| `next_target` / `previous_target` | | Swipe left / right | Next / previous speaker or group |
| `favorites` | | Swipe up, from 0.12 | Sends the Favorites names with `show_favorites` |
| `play_favorite` | `index`, from 0, and `name` from 1.0 | Tap a favorite | Plays it on the selected speaker, then answers with `show_message` |
| `select_target` | `index`, from 0 | Choosing a speaker card (1.0+), or a tap in the list before 0.12 | That speaker or group |
| `speaker_types` | | The speaker list is new to the knob, from 1.0 | Answers with `show_speaker_types` (`types`, as `a\|b\|c`), for the speaker cards |
| `progress` | | The knob wants the song's position, from 1.0 | Answers with `show_progress` (`title`, `position` and `duration` in seconds, `can_seek`) |
| `seek` | `position` in seconds, `title` | A spot was picked in the song, from 1.0 | Jumps there, and plays if paused; nothing if the song has changed |
| `sleep_stop` | `index` of the speaker the timer was set on | The sleep timer ended, from 1.0 | Fades out over about 20 s, stops the music, then puts the volume back |
| `sleep_cancel` | | A touch or turn during that fade, from 1.0; repeated each second until the blueprint answers | Puts the volume back and lets the music play on |
| `refresh` | | The knob connects to Home Assistant | Just sends the status |

After every change, and whenever a watched player changes, the blueprint
calls the knob's `esphome.<name>_show_status` action with the selected
speaker's name and position, the whole speaker list, its volume (0–100,
the average for a group, or -1), whether it's playing, and the title,
artist and album art path.

From 0.12 the knob also has `show_favorites` (`names`, as `a|b|c`) and
`show_message` (`message`, shown for 2.5 s). A hold that gets no
`show_message` within 6 s says "No answer. Update the blueprint", and
Favorites with no answer in 5 s says "Couldn't load favorites".

**Moving the music** (`move_here`): if Spotify plays somewhere else and
lists the selected speaker as a device (matched by name, without case),
Spotify moves there; a paused song is started there too. If Spotify refuses
or doesn't answer, the blueprint tries again before it gives up. A WiiM that
hasn't played Spotify lately is often listed by a 40-digit code, its Spotify
ID, instead of its name; the blueprint works that code out from the WiiM's
own ID (WiiM or LinkPlay integration), so it is matched too. Other music on a speaker that can group (a WiiM) is
joined with the selected speaker, so it plays on both. Otherwise the knob
says why: "Already playing here", "X isn't in Spotify", "X hasn't answered yet",
"Can't move this music" or "Nothing playing".

**Favorites** (`play_favorite`): a Spotify link moves Spotify to the
selected speaker first, waits up to 5 s for it to arrive, then plays; a
script runs with `speaker` and `speakers`; other media plays on the
speaker. The list is your own favorites, then up to 20 in all with your
Spotify playlists, names shortened to fit. Spotify can reorder its list, so
from 1.0 the knob also sends the name it showed and that name decides; if
it's gone, the knob says "Favorite not found".

## Volume

- **Detents are added up.** The dial has 30 detents per turn. The knob adds
  them up and sends one `rotate` about every 200 ms, so a fast spin is one
  event, not thirty.
- **Never replay a backlog.** The blueprint runs one turn with at most one
  waiting and drops the rest. An Echo group can take over a second per
  change; replaying every detent would keep the volume moving after you
  stop.
- **Groups keep their balance.** For a speaker group, each speaker steps by
  the same amount from its own level, and speakers that land on the same
  level share one call. A group-wide volume set (as Spotify does) would put
  every speaker at one level.
- **Volume overrides** let a speaker's volume go through another entity:
  for example a WiiM's Alexa entity through its WiiM entity, which responds
  in about 30 ms rather than seconds.
- **Echos move in their own levels.** An Echo has 30 volume levels, one
  per press of its button (about 3.33%). On an Echo or Alexa group each
  click is one level, snapped to them; other speakers use Volume per click
  (2%). An Alexa speaker is one from Alexa Media Player (it has a
  `last_called` attribute).
- **Spotify's volume when Spotify plays here.** If the Now playing player
  is Spotify and it plays on the selected speaker, a turn sets Spotify's
  volume, as the Spotify app does. On an Echo that's quicker than Alexa's
  route through Amazon. The blueprint then reads Spotify again at once
  rather than waiting for an exact level, which an Echo may report rounded.
- **Spotify is read again after a tap.** Home Assistant polls Spotify every
  30 s, so after play / pause or a skip the blueprint asks for its state
  at once; otherwise the knob's pause could be undone by a stale "playing".
- **The screen shows the volume Home Assistant reports,** not a guess.

## Now playing

The **Now playing source** input decides whose song is shown and which
player play, pause and skip go to:

| Source | Shows and controls |
| --- | --- |
| Always the player above | The chosen player, for example Spotify. |
| Follow the selected speaker | The selected speaker or group (or a member, or its volume override) if it's playing; else the chosen player if it's playing; else a paused one with a song. |
| Whatever is playing | The chosen player if it's playing, else any speaker, group member or override that is; else a paused one with a song. |

### Album art

The knob never talks to Spotify, Amazon or the WiiM. Home Assistant gives
it a path into its own media proxy, and the knob downloads the picture
from Home Assistant:

```mermaid
sequenceDiagram
  autonumber
  participant Src as Music service<br/>(Spotify, Amazon, WiiM)
  participant MP as Media player entity
  participant HA as Home Assistant<br/>blueprint and media proxy
  participant Knob as Knob (ESPHome)
  Src-->>MP: new song, cover image URL
  MP-->>HA: state change: entity_picture is<br/>/api/media_player_proxy/...?token=...
  HA->>Knob: show_status(..., art_path)
  alt art_path is the same as last time
    Note over Knob: keeps the picture it has<br/>(volume changes don't download again)
  else art_path is empty
    Note over Knob: shows the music-note placeholder
  else art_path is new
    Knob->>HA: GET art_path from the connected<br/>Home Assistant (port 8123)
    HA->>Src: fetches the cover image
    Src-->>HA: image
    HA-->>Knob: image
    alt a JPEG that downloads
      Note over Knob: decodes it, scales it to 172 x 172 and shows it
    else download fails, or not a JPEG
      Note over Knob: shows the music-note placeholder
    end
  end
```

- **Which player's art** depends on the blueprint's "now playing" setting
  above.
- **The path carries a short-lived token** for that one picture, so the
  knob needs no Home Assistant login.
- **Where it downloads from:** the Home Assistant that's connected to the
  knob, at its IP address on port 8123 (firmware 0.10 and later). If your
  Home Assistant uses another port, set **Home Assistant URL for album
  art** in the automation, and the blueprint sends full picture URLs
  instead. A full URL from the player (some integrations send one) is used
  as is.
- **Nothing playing, or a source without a cover** (some radio and line-in
  sources) also shows the placeholder.

## The screens

| Screen | Shows | Gestures |
| --- | --- | --- |
| Main | Battery meter at the top (a bolt on USB power, red when low), volume arc, speaker name, a dot per speaker, album art, title (scrolls if long), artist. At the bottom, a swipe-up hint with a moving wave while music plays (a list icon otherwise), which becomes the volume number for 3 s while the volume changes. When paused, the art dims under a play symbol (a tap plays). Pausing pulses a pause symbol twice before the play symbol settles; playing pulses the play symbol once as the overlay clears. | All of the events above. Swipe down from the top for settings, swipe up for Favorites. |
| Speakers | One card per speaker or group, with what it is (WiiM Mini, Alexa stereo pair) and a dot for each. | Tap the speaker's name on the main screen to open it. Turn to go through the cards; resting 1 s on one selects it, and the card stays 3 s more. A tap selects it and closes the cards. Hold to also move the music there. Swipe up or down, or leave it 4 s, to close it. |
| Favorites | Your favorites and Spotify playlists, with "Plays on" and the selected speaker. | Turn or drag to choose, tap to play; swipe down from the title, or with the first row showing, to go back. |
| Jump to | A counter for a spot in the song, such as 1:30 of 3:00. | Tap the progress bar under the album art, or the song's title. Turn to a spot and stop: after 1.5 s (or a tap) the music jumps there, once. A swipe leaves it alone. |
| Sleep timer | Minutes until the music fades out and stops: off, or 5 to 120. | Hold the clock, or Settings → Sleep timer. Turn and stop, or tap. The minutes left show by the battery and on the clock. |
| Settings | Brightness, Vibration, Display & power, Sleep timer, Accent color, About. | Tap Brightness and turn; tap the others to open them; swipe up to go back. |
| Display & power | Clock face, Screen off (30 s, 1, 2, 5 or 10 min, or never), Dim at night, Knob sleeps (on battery), Power saver. | Tap a row to change it, or tap it and turn; swipe up to go back. |
| Accent color | A hue ring around the edge with a preview in the middle. | Drag or tap the ring, or turn the dial; tap the middle to go back. |
| About | Network, signal, IP address, battery, firmware, uptime, credits. | Tap or swipe up to go back. |
| Clock | Analog or digital, with the date and the speaker's name and volume. | A tap or turn goes back to the main screen and does nothing else. A hold opens the sleep timer. |

**Idle:** menus close after 15 s. While music plays, the album art fills the
screen after 15 s, with the volume ring around it and the song at the
bottom; a turn changes the volume right there, a
swipe changes the speaker straight away, and a tap brings the main screen back.
The clock comes after 45 s, playing or not, and music starting brings the main
screen back. The screen turns off after 2 min (Settings → Display & power). On the clock
or a dark screen a tap or the first click only wakes it, but a swipe also counts.
A swipe shows the next speaker's name at once, before Home Assistant answers.
Pausing on the big album art keeps it open, with a pulsing pause sign. The
menu, album art and clock times are substitutions at the top of the config.

**Sleep on battery:** while music plays on the knob's speaker, the knob stays
awake with the screen off, so a skip works at once. An hour after the last
touch or the end of the music (5, 15 or 30 minutes, 1 hour or never, under
Settings → Display & power → Knob sleeps) it goes into deep sleep, with Wi-Fi
off. To protect the battery, music stops counting after 4 hours without a
touch, and with the battery under 20% the knob sleeps after 15 minutes idle,
music or not (never still means never). A turn, a touch or USB power wakes it; it then takes a
few seconds to reconnect. It doesn't sleep on USB power or while a sleep timer
runs. **Go to sleep** on its device page in Home Assistant does it right away.

**Dim at night** caps the backlight at 35% while Home Assistant's sun is
below the horizon (`sun.sun`, elevation under -3 degrees). It doesn't
change the brightness setting, so the screen is back to normal in the
morning. Without the sun integration it does nothing.

**Vibration** (Settings → Vibration) has a switch for each action: Dial (per
detent), Play / pause, Skip track (twice), Swipe (off to start with) and
Hold. Turning one on plays how it feels. **Strength** is Light, Medium or
Strong. It starts on Strong, for a knob on a table; Medium or Light suits one
held in the hand.

**Settings are kept across restarts:** brightness, vibration and its
strength, clock face, screen-off time, dim at night, power saver and accent color.

## The firmware, inside

- **ESPHome 2026.12** with LVGL 9 for the screen; no custom drivers. The
  display is the ST77916 (driven as `mipi_spi` model `JC3636W518V2`),
  touch the CST816, haptics a DRV2605.
- **Gestures are worked out in the firmware,** not with LVGL buttons, so
  one touch only ever sends one event.
- **The pure logic** (gesture classification, the main-screen tap zones,
  the settings row hit-test, the battery curve, Wi-Fi quality and the
  accent color maths) is in `esphome/knob_logic.h`, with C++ unit tests in
  `tests/native/` that run on a computer.
- **The dial isn't a quadrature encoder:** each detent is one pulse on one
  of two pins (clockwise GPIO 8, anticlockwise GPIO 7). The pins are
  sampled every millisecond by a hardware timer (`knob_dial.h`), because
  screen redraws can hold the main loop long enough to miss a pulse on a
  fast turn.
- **Touch and vibration have their own task** (`knob_touch.h`), for the same
  reason: a quick tap could come and go during a redraw. The task reads the
  touch chip every 10 ms while a finger is down, queues each touch and lift
  for the main loop, and plays a tap's vibration as the finger lifts.
- **The last six covers stay in memory** (`knob_art.h`), so going back to a
  speaker or a recent song doesn't load its cover again. They are gone after
  deep sleep or a restart.
- **While you turn,** the screen shows the volume the turn started from
  plus your clicks, and ignores what the speaker reports until 2.5 s after
  the last click. For a single speaker the knob's level is set exactly, so
  a speaker that reports late (an Echo) can't make the number jump back or
  lose clicks. The next turn is sent once the speaker confirms the last,
  so a big turn on an Echo lands in two steps.
- **Battery** in Home Assistant: `Battery` (%, unknown on USB power, since
  the rail is then the charger) and `USB power`. The reading is averaged
  over 30 s.
- **Battery level** comes from the system voltage (a 1:2 divider on
  GPIO 1) through a LiPo curve; over about 4.35 V means USB power.

See the [development plan](DEVELOPMENT_PLAN.md) for the full pin map and
how each stage was tested.

## Requirements

| | Minimum | Tested with |
| --- | --- | --- |
| Knob | GUITION JC3636K518C-I-YR1 or Waveshare ESP32-S3-Knob-Touch-LCD-1.8 | JC3636K518C-I-YR1 |
| Home Assistant | 2025.4 (blueprint) | 2026.12 |
| ESPHome (to build) | 2026.12.0 | 2026.12.1 |
| Speakers | Any `media_player` with volume set | WiiM, Echo, Alexa groups, Spotify |
| Alexa (optional) | Alexa Media Player; PRs #3886, #3887, #3888 recommended (see the README) | AMP test build `v5.27.0-knob.1` |
| Network | The knob must reach Home Assistant over HTTP for album art | |
| Internet for updates | The knob fetches updates from GitHub Pages over HTTPS | |
| Building firmware (extra secure setup only) | About 2 GB of free memory; a computer, or a Home Assistant with 4 GB+ RAM | A Mac. A 2 GB Raspberry Pi CM4 running Home Assistant ran out of memory |

### Sleep timer

The knob counts down and stays awake meanwhile (the screen can be off). At
the end Home Assistant fades the speaker the timer was set on down to a
fifth over about 20 s, stops it, and then puts its volume back. A touch or a
turn during the fade keeps the music on. Moving the music with a hold moves
the timer too. Restarting the knob, or running its battery flat, loses it.

## Limits

Known limits, roughly in order of how much you'd notice them:

- **Wi-Fi is weak in the metal case:** about −80 dBm a room away from the
  router. It works, but keep the knob within reasonable range. Power saver
  saves battery but can make a weak link less reliable.
- **Battery life depends on the second chip.** The knob sleeps on
  battery an hour after the last touch or the music stops, but the board's second chip never does until you
  [put it to sleep](BATTERY.md#put-the-second-chip-to-sleep). See
  [Battery life](BATTERY.md) for the tests. The battery level is an estimate
  from the voltage.
- **Waking from sleep takes a few seconds,** because the knob has to rejoin
  Wi-Fi and Home Assistant. A light circles until it's ready.
- **Echo volume is heard 1 to 2 s late:** Alexa Media Player sends it
  through Amazon. It's quicker when Spotify plays on the Echo. Without the
  Alexa Media Player changes above, the volume also shows about 5 s late
  and an Alexa group is one speaker.
- **Album art must be JPEG,** as Spotify's is. Other formats show the
  placeholder.
- **Text is Latin-only:** titles in other scripts show missing characters.
- **Up to 8 position dots;** more speakers still work by swiping.
- **The dial doesn't press;** presses come from the touch screen.
- **Turns while Home Assistant is disconnected are dropped,** on purpose,
  with a "Not connected" message.
- **Volume overrides aren't watched:** if a speaker's volume changes only
  on its override entity, the screen catches up on the next change.
- **Changing Wi-Fi** is over Bluetooth after a tap on the knob, or over
  USB; there's no setup hotspot, for security. See
  [Changing Wi-Fi](SECURITY.md#changing-wi-fi).
- **One knob per automation.** For a second knob, make a second helper and
  automation.

## Troubleshooting

| Problem | Try |
| --- | --- |
| "No answer. Update the blueprint" after a hold, or "Couldn't load favorites" | The blueprint is older than the knob: re-import it (GitHub can serve the old file for about 5 minutes). Check **Knob ESPHome name** is set in the automation, and the automation's traces. |
| "X isn't in Spotify" | Spotify doesn't list that speaker as a device, or names it differently. For a WiiM, first re-import the blueprint: older versions missed a WiiM that Spotify lists by a code. Otherwise, play something on it once from the Spotify app, or rename it to match. |
| Album art says "Artwork didn't load" | The download timed out (4 s), usually on a weak or crowded Wi-Fi link. The next song tries again. Move the knob closer to an access point, or onto a quieter one. |
| Album art never shows | Check the art is a JPEG (Spotify's is). If Home Assistant isn't on port 8123, set **Home Assistant URL for album art** in the automation. The knob's logs show the URL it tried. |
| Knob says "No Wi-Fi. Tap to allow setup" | It lost its network for over a minute. If the router is just restarting, wait; otherwise tap and set it up over Bluetooth ([Changing Wi-Fi](SECURITY.md#changing-wi-fi)). |
| No firmware update offered | The knob checks every 6 hours; press **Check for updates** on its device page to check now. Knobs on the extra secure setup never get GitHub updates, by design. |
| Update fails | Check the knob's logs for "Failed to fetch manifest" (no internet, or the time isn't set yet after a restart: wait a minute and retry). |
| "Not connected" | The knob isn't connected to Home Assistant: check the ESPHome integration, and Wi-Fi signal under Settings → About. |
| Screen stays dark after a restart | Firmware 0.7.1 and later always start lit. Touch or turn to wake. |
| ESPHome Builder install fails right after "Downloading ESP-IDF" | Home Assistant ran out of memory (check **Settings → System → Logs → Host** for "Out of memory"). Build on a computer instead, or stop large add-ons first. |
| Turning does nothing | Check the automation is on and its **Knob** is this device. |
