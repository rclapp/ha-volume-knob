# Development plan

Status, 22 December 2026: 1.0 is being prepared. Stages 0 to 5b are done.
[After 1.0](#stage-5c-right-after-10-owner-decision-2026-12-22): several Spotify
accounts, and grouping speakers from the knob. This page is the project's
working record: older stages are kept as they were written, so some of what
they describe has changed since. For how the knob works today, see
[How it works](HOW_IT_WORKS.md).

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
| Dial | Clockwise pulse 8, anticlockwise pulse 7 | Not a quadrature encoder: one pulse per detent on one pin. Also wake pins from deep sleep. |
| Battery voltage | GPIO 1 (ADC1 channel 0), 1:2 divider | Reads the system rail; over about 4.35 V means USB is connected. |
| Vibration motor | DRV2605 haptic driver, on the touch chip's I²C bus | For a click feel per detent and for confirmations. |
| Dial press | None | The dial only turns. Presses come from the touch screen. |

GUITION's instructions (JC3636K518C_I_W, in Chinese) confirm the ESP32-S3R8
(8 MB octal PSRAM), 16 MB flash, ST77916 display, CST816 touch, 5 V supply,
about 1.3 W and 160 g. They don't cover the battery; the side slide switch
on the base is probably its power switch.

The factory firmware opens a Wi-Fi hotspot "My-Ap" (password 12345678) for
setup and has a web page, Bluetooth audio ("TAIJI_KNOB_AUDIO", through the
second chip) and Bluetooth volume control for a computer ("TAIJI_KNOB_HID").
A fast swipe up from the bottom opens its main menu.

## Software

ESPHome 2026.12 has everything the knob needs built in, so no custom
drivers are required:

| Need | ESPHome component |
| --- | --- |
| Display | `mipi_spi` with model `JC3636W518V2` (its startup sequence is this panel's ST77916 one) and the knob's own pins |
| Touch | `cst816` |
| Dial | two `gpio` `binary_sensor`s, one per direction, counted in a template sensor (`rotary_encoder` counts once and stops) |
| Screen layout | `lvgl` |
| Album art | `online_image`, from Home Assistant's media proxy URL |
| Battery | `adc` |
| Sleep | `deep_sleep` |
| Wi-Fi setup | `improv_serial`, so the Wi-Fi password is typed into the browser during flashing and never put in a file. (`captive_portal` was dropped in 0.9.1: its hotspot page includes a firmware upload.) |

The firmware is built in this project's development sessions, flashed the
first time over USB from a browser with [ESPHome Web](https://web.esphome.io),
and updated over Wi-Fi after that.

## Work plan

Each stage ends with something to try on the knob. Volume tests use
speakers with nothing playing.

### Stage 0: first look (owner, about 30 minutes)

- Check the label: GUITION JC3636K518C-I-YR1 or a Waveshare
  ESP32-S3-Knob-Touch-LCD-1.8.
- Charge it, and try the factory firmware: screen, touch, turning and
  pressing the dial. Note what the demo shows.
- Open [ESPHome Web](https://web.esphome.io) in Chrome or Edge on a
  computer, plug the knob in with a USB-A to USB-C cable, and click
  **Connect**. Note which chip is listed. It must be the ESP32-S3; if it
  says ESP32, flip the USB-C plug. Don't install anything yet.
- Optional: back up the factory firmware with `esptool`, so it can be put
  back.

### Stage 1: hardware check firmware

A test build that confirms every pin before any real features:

- The screen shows a test pattern, the dial count, the button state, the
  touch position and the battery voltage.
- Backlight dims and brightens with the dial.
- Wi-Fi setup in the browser during flashing; it then appears in Home
  Assistant's ESPHome integration.

Done when every part works. A wrong pin is fixed here.

**Results (20 December 2026): done.**

| Part | Result |
| --- | --- |
| Display | Colours in the right order, picture centred. |
| Dial | 30 detents per full turn (12° each). Clockwise +1, anticlockwise −1. Two pulse pins, not a quadrature encoder (see Hardware). No press. |
| Touch | Axes the right way round. Edges read x 9–349, y 0–358. Taps register. |
| Battery | 4.67–4.74 V on USB; 3.96–4.08 V on battery. The side switch powers it off and on. |
| Backlight | Dims from Home Assistant (15% clearly dimmer). |
| Wi-Fi | Weak in the metal case: −70 to −81 dBm, usually about −79, with power saving off. Joins the network again within seconds after a power cycle. |

Small fix for later: the Dial sensor has no value until the first click
after a restart.

### Stage 2: controls through Home Assistant

**Results (20 December 2026): done.** Every control works from the knob
with a plain text screen: turning on a WiiM, an Echo and an Alexa group;
hold to change speaker (with a buzz); swipes; tap; edge taps
for track skips, tested with Spotify playing on a phone. `select_target`
waits for the speaker list in stage 3.

Firmware updates: build on the Mac (`esphome compile`, about 40 s once the
toolchain is installed) and upload with `esphome upload --device
<knob address>`. ESPHome's own OTA compresses the image and took about 15 s
at -80 dBm, where the web page upload failed every time.

**Found while testing:**

- Volume on the WiiM follows each click within about 30 ms.
- Echo volumes reach Home Assistant about 5 s late: Alexa Media Player keeps
  the new level but waits for Amazon's push before writing the state. The
  screen shows old levels meanwhile, and clicks in that window step from
  them. The fix belongs in Alexa Media Player: write the state as soon as
  the volume is set.
- Holding still drifts more than 25 px, so a hold now allows 40 px, takes
  0.6 s, and the screen shows "Hold..." while it counts.
- Haptics: the DRV2605 answers at 0x5A. With its defaults the motor is
  barely felt. At a higher voltage, LRA open-loop mode gives a clear buzz
  (used for a completed hold) and ERM mode a lighter click (for detents
  later). `esphome.volume_knob_haptic_test` tries modes and effects.

- The dial and touch send `esphome.volume_knob` events: detents added up
  and sent about every 200 ms; press, double press and long press;
  swipes, taps and skip buttons.
- Set up the blueprint with a short speaker list, starting downstairs.
- Try each control on one WiiM, one Echo and one Alexa group.

Done when every control works from the knob, with only a plain text screen.

### Stage 3: the real screen

- Volume arc, speaker or group name, and the speaker's position in the list.
- Song title, artist and album art from Spotify.
- Swipe area at the bottom, album art tap, skip buttons.
- The speaker list, to jump straight to a speaker or group.
- The first touch after the screen wakes only wakes it.
- **Settings screen**, opened by swiping down from the top edge (a small
  handle at the top shows it is there), closed by swiping up or after about
  10 s. Tap a row to pick it, turn the dial to change it:
  - Brightness, kept on the knob.
  - Wi-Fi: signal, network, IP address. (Wi-Fi is changed over USB; no
    setup hotspot, for security.)
  - Power: battery level and charging, screen-off time, "Sleep now". The
    side switch stays the real off switch.
  - About: firmware and ESPHome versions, uptime, MAC address.

  A swipe down rather than a gear icon: the round screen has little room,
  a tap in the middle is play or pause, and left and right swipes change
  speaker. Swipe up is kept for the speaker list.

**Stage 3 results (firmware 0.4):**

- Redesigned from the design review (one typeface, Inter; one accent,
  amber #FFB547; 172 px album art; thin arc with a thumb; dots for the
  speaker position; grey pill for messages). The mockups are in the
  "Volume knob screen redesign" design canvas.
- **Idle clock**, analog or digital, picked under Settings → Clock face
  and kept across restarts. Time comes from Home Assistant. It replaces
  the main screen after 5 s idle when nothing is playing, or 30 s when
  something is; music starting brings the main screen back. The screen
  turns off after 2 min idle. A touch or click on the clock goes back to
  the main screen and does nothing else.
- The knob asks Home Assistant for its status when it connects, so a
  restart no longer leaves placeholders on screen.
- Still to do from the list above: Wi-Fi setup hotspot row, "Sleep now",
  MAC address.

**Firmware 0.5:** settings rows react to a tap. Tapping "Click on turn",
"Clock face" or the new "Wi-Fi saver" row flips it; tapping Brightness
picks it so the dial can change it. Wi-Fi saver turns on the radio's
light power saving (off by default because of the weak signal through
the metal case) and is kept across restarts.

**Firmware 0.6:** the Wi-Fi, battery and version lines moved off the
settings screen into an About row, which opens an About screen: network,
signal, IP address, battery, firmware, uptime, and credits (the `author`
substitution, and "Built with Claude"). A tap or swipe up goes back.

**Firmware 0.7:** Settings → Accent color opens a hue ring around the
edge of the screen. Turn the dial (5 degrees a click) or touch and drag
the ring; tap the middle or swipe up to go back. The hue is kept across
restarts and recolours the volume arc and number, switches, brightness
bar, selected-row outline, the analog clock's second hand and the
credit. Saturation and brightness stay fixed so text stays readable.
Hue 37 is the original amber; about 200-215 ("Meter blue") is close to
the blue of hi-fi meter lights.

### Stage 4: battery and power

- **Battery meter on the main screen** (owner request): a small battery
  icon and percentage, a charging mark on USB, and red when low. Uses the
  averaged reading and the voltage curve below.
- **EQ settings** (owner request, to explore): pick a speaker's EQ preset
  from the knob. WiiM exposes its presets in Home Assistant as sound modes
  (`media_player.select_sound_mode`); check what Echos expose through Alexa
  Media Player. Probably a "Sound" row or a screen reached from the
  speaker, with the dial choosing the preset.

- **Screen timeout setting** in the settings screen (for example 30 s, 1
  min, 5 min, never), kept across restarts, instead of the fixed 60 s.
- **Idea from stage 3 testing:** a sound visualizer around the album art.
  Spotify and Home Assistant don't expose the audio, so it would be an
  animation that follows playback state (and maybe tempo from track
  metadata), not a real spectrum. Decide whether that's worth it.

- Battery level and charging, also shown in Home Assistant.
- Screen off after 60 s idle, deep sleep after an hour on battery, and
  waking by dial or touch.
- Low battery warning and protection.
- Brightness that follows the sun.
- A short vibration per volume step and on speaker changes, from the
  DRV2605 motor driver, with a setting to turn it off.

**Done in 0.11:** battery meter on the main screen (bolt on USB, red under
15%), the reading averaged over 30 s, Battery and USB power sensors in Home
Assistant; a Display page (Settings → Display) with the clock face, a
screen-off time (30 s to 10 min, or never) and Dim at night (caps the
backlight at 35% while `sun.sun` is below -3 degrees). Also fixed: a fast
turn lost detents, because the dial pins were polled once per main loop and
screen redraws hold it 60-140 ms; they're now counted in an interrupt
(`knob_dial.h`). A standing-wave animation under the art while music plays
(`knob::wave_height`), and pausing or playing animated on the art (a pulsing pause symbol, then
the play symbol a tap would use). Tested on the owner's knob, which added:
taps animate at once rather than after Home Assistant reports the change;
Settings → Vibration, a switch per action (dial, play / pause, skip, swipe,
hold), with taps on the dial's light tick after stronger clicks felt too
harsh; "Artwork didn't load" under the music note when a download fails;
swipes on the idle clock; a 4 s request timeout (an art download on a weak
link froze the knob for 10 s); exact turn levels for slow speakers (Echo).
Blueprint at the same time: a followed group shows a song only when the
whole group plays, and Spotify only when it plays on the selected speaker.
Still open: deep sleep on battery, low-battery protection,
EQ.

**Done in 0.12:** hold moves the music to the selected speaker (Stage 5),
swipe up opens Favorites (Stage 5b) and swipe down closes it, a list icon
over swipe up, two light ticks and "Charging" when plugged in
(`knob::usb_state`, from the raw battery reading), and "No answer. Update
the blueprint" when a hold gets no reply. Blueprint at the same time: Echos
step one of their 30 levels per click, Spotify's volume when Spotify plays
on the speaker, and Spotify read again right after a tap. Tested on the
owner's knob: moving Spotify between Echos, groups and Living Room, and
playing playlists from Favorites.

**Done in 1.0:** speaker cards (tap the name, turn, rest to select), jump to
a spot in the song, a sleep timer from the clock, full-screen album art while
music plays, deep sleep on battery with waking on a turn, a touch or USB power,
a low battery warning and shutdown, softer vibration with three strengths, the
last six covers kept in memory, touch read in its own task, and a switch to a
stronger access point when the signal gets weak. The second chip can be put to
sleep, from the browser too. Blueprint at the same time: a move that Spotify
refuses is tried again, Spotify is read again when a speaker starts or stops,
and an Echo's old song no longer shows on the wrong speaker.

**Still open from this stage:** EQ, and brightness that follows the sun.

### Stage 5: move the music between speakers (owner request)

**Move the music here** (owner decision, 2026-12-21): swipe to a speaker,
then **hold**, and what's playing moves to it. Hold stops changing speaker:
swipes and the list already do that, and a hold suits a deliberate action.

What can move, from the owner's setup:

| Music on | Moves with | Reaches |
|---|---|---|
| Spotify (most listening) | `media_player.select_source` on the Spotify entity, with the speaker's Spotify Connect name | Every Echo and Alexa speaker group, and WiiMs that Spotify lists. Spotify lists only devices it can see, so a sleeping WiiM may be missing. |
| A WiiM's own source (radio, line in) | `media_player.join` (WiiM to WiiM only) | Other WiiMs. That adds a speaker rather than moving; true moving needs an `unjoin` of the old one, to be tested. |
| Amazon Music on an Echo | Nothing reliable in Alexa Media Player | The knob says it can't move this music. |

**Music Assistant** (owner decision, 2026-12-21: plan for it, for testers
who run it; the owner's house stays on Spotify for now):

| Area | Without it | With a Music Assistant player |
|---|---|---|
| Move the music | Spotify name matching; WiiM join; nothing for Amazon Music | `music_assistant.transfer_queue` from the playing player to the selected one, any source |
| Now playing | Rules in `player` (Spotify's device, group members, overrides) | The selected speaker's own Music Assistant player has its queue: use it first |
| Album art | Full-size covers through Home Assistant's proxy | Possibly smaller pictures from Music Assistant; to check |

- **Detect it, don't configure it:** a speaker counts as Music Assistant
  when its entity belongs to the `music_assistant` integration
  (`integration_entities('music_assistant')`). Its own entity, or its
  volume override, can be the Music Assistant one.
- **Order in `move_here`:** Music Assistant on both ends first, then
  Spotify, then WiiM join, then "Can't move this music". The messages stay
  the same.
- **Tests** with mocked Music Assistant players: move between two, a
  Music Assistant player as the target of Spotify (Spotify still wins when
  it is what plays), and a speaker that isn't Music Assistant.
- **Echo caveat:** Music Assistant's support for playing to Echos is
  limited, so in a house of Echos Spotify stays the main path. Check what
  the current Music Assistant release supports before writing docs.
- **Needs a tester** with Music Assistant (Sonos or Cast ideally); the
  owner doesn't run it.

**How it works:**
1. The knob sends `move_here` on a hold (0.12). Old knobs still send
   `long_press`, which keeps meaning "next speaker".
2. The blueprint finds the music: the playback player (Spotify) when it is
   playing, else the first playing speaker in the list.
3. It picks the method: Spotify, if the selected speaker's name (or its
   group's name) is in Spotify's `source_list`, matched without case;
   otherwise WiiM join when both ends are WiiMs. Otherwise nothing moves.
4. It tells the knob what happened with a new `show_message` action: "Moved
   to Kitchen", "Nothing playing", "Already playing here", "Can't move this
   music", or "Kitchen isn't in Spotify" when Spotify can't see it.
5. Follow mode then shows the song on the new speaker by itself, because
   Spotify's `source` now names it.

**Knob (0.12):** while holding, the toast reads "Hold to move here" from
0.25 s; at 0.6 s the hold click, "Moving music...", then the blueprint's
message. The release notes and README say Hold has a new job.

**Tests:** blueprint tests for each row of the table and each message
(Spotify name matching, a group, a missing device, nothing playing,
already there, old `long_press`). On the knob: move Spotify from a WiiM to
an Echo, to an Alexa group and back, with the owner there to hear it.

**Later:** an optional "Spotify names" input if a speaker's Spotify name
differs from Home Assistant's.

### Stage 5b: Favorites (owner design, 2026-12-21)

**Status:** built with 0.12, in testing on the owner's knob. Blueprint:
inputs "Favorites" and "My favorites", events `favorites` and
`play_favorite`, 9 tests. Firmware: swipe up opens Favorites (the speaker
list is gone), `show_favorites` action, a finger drag scrolls the list
(LVGL's own roller), a tap plays the row tapped, a swipe sideways goes back,
"Couldn't load favorites" if the blueprint doesn't answer in 5 s.

**Gestures, new map:**

| Gesture | Now | After |
|---|---|---|
| Swipe left / right | Next / previous speaker | Same: pick the place |
| Hold | Move the music here (0.12) | Same: swipe to a speaker, hold, the music moves there |
| Swipe up | Speaker list | **Favorites** |
| Swipe down | Settings | Same |
| Tap / edge taps | Play or pause / skip | Same |

The speaker list goes away: swiping sideways picks the speaker, and the
name at the top shows which one. With many speakers it may come back as a
row in Favorites ("All speakers ›"); decide after living with it.

**The Favorites page:**
- A list like the speaker list, with a line at the top: "Plays on Living
  Room" (the selected speaker).
- Turn the dial **or** drag with a finger to scroll; both work, and the
  highlighted row follows either. Tap a row to play it.
- It plays on the selected speaker, with no extra question. To put it
  somewhere else, swipe to that speaker first, or play it here and hold
  on the other speaker to move it. (Asking "which speaker?" after each pick
  was considered; it adds a step every time, so it isn't the default.)
- Swipe down to go back; it closes by itself after 15 s like the other
  menus.
- Later, if wanted: a second section with the current queue or recent
  tracks.

**Where favourites come from** (blueprint input "Favorites from"):
1. **Spotify playlists:** read from Spotify (`media_player.browse_media`
   on the Spotify player, the user's playlists, first 10 to 20). Spotify
   only answers while it's been active, so keep the last list in a helper
   and say "Open Spotify once to load favourites" if there is none.
   Playing: select the speaker as Spotify's source, then `play_media` with
   the playlist's URI on the Spotify player.
2. **My own list:** names with either a Spotify link or a Home Assistant
   script. Scripts cover anything else: a radio station, a WiiM preset
   through the owner's own command, a scene. This is also how testers
   without Spotify use it.
3. (With Music Assistant, see Stage 5: its favourites, played with
   `music_assistant.play_media`.)

WiiM presets aren't offered directly: the owner's Home Assistant has no
preset action or entity for the WiiMs, and reaching them needs commands
sent to each speaker's address, which is too fiddly for testers.

**Knob and blueprint protocol:** swipe up sends `favorites`; the blueprint
answers with the names (a new API action like `set_targets`, max about 20,
names shortened to fit); a tap sends `play_favorite` with the index. The
knob shows "Loading..." until the names arrive and "No favourites set up"
if the list is empty.

**Tests:** blueprint tests for each source (Spotify list, cached list,
empty, own list with a link, own list with a script, speaker not in
Spotify). Native tests for the list scrolling with the dial and the
finger. On the knob: play a playlist on an Echo, on a group, on Living
Room, then hold on another speaker to move it.
- **A knob per zone** (owner request): one knob for upstairs, one for
  downstairs, each cycling only through its own speakers. The blueprint
  already allows this: each automation is tied to one knob (the event's
  `device_id`) and has its own speaker list and helper. To do: try it with
  two knobs, write a "Several knobs" section in the README, and see whether
  the helper can be made automatic so a second knob is less setup.

### Stage 5c: right after 1.0 (owner decision, 2026-12-22)

Two features in one release, since both change how the knob decides where
music plays and whose it is. Not in 1.0, which is nearly done.

**Switch between Spotify accounts**
- **Switching:** Favorites (swipe up) shows whose list it is at the top. A
  tap on the name goes to the next account, and the knob remembers it. A
  favorite plays from the chosen account.
- **Everything else follows the music:** volume, play, skip, jump and move
  act on the account that plays on the selected speaker, whichever is
  chosen. When both or neither play there, the chosen one counts.
- **Blueprint:** more than one "Now playing player", each a Home Assistant
  Spotify entry of its own. One Spotify developer app serves them all (up to
  5 added users, each with Premium). A sign-in lasts 6 months, so the setup
  guide must say what to do when it runs out.
- **Echo limit:** Spotify shows an Echo to the account linked in the Alexa
  app. Another account sees it only after "Alexa, Spotify Connect", and users
  report losing it again within a day. The knob can only move music to
  speakers in that account's `source_list`; it should say so when one is
  missing.
- **To test first, with a second account:** after that command on one Echo,
  does another Echo or an Alexa group show up too? How long does it last? Do
  WiiMs show up without being used first?
- **Other services later, in the same list:** Tidal through Music Assistant.
  Amazon Music only as a start by name on an Echo: Music Assistant has no
  source for it, and its playlists can't be listed.

**Multi-room: group speakers from the knob**
- **WiiMs:** add a WiiM to the one that plays, or take it out again, with
  `media_player.join` and `unjoin`. To test: what the others do when the
  leader leaves, and how long joining takes.
- **Echos:** groups are made in the Alexa app; the knob uses those that
  exist, as it does now.
- **Volume:** a group made here turns like an Alexa group does, each speaker
  by the same step.
- **Open:** the gesture. The speaker cards are the natural place, but a hold
  there already moves the music.

### Stage 6: daily use test (about a week)

- Use it normally. Note anything slow, confusing or unreliable.
- Measure battery life, and how quickly it is usable after sleep.
- Fix what turns up, then drop the draft label.

### Stage 7: publish

- The repository is public and testers have been on 0.12.
- 1.0: the release, its notes and a post on the owner's blog.
- After that: the Home Assistant community's Blueprints Exchange.

## Learnings from Rotary Remote

Rotary Remote is another project on the same Waveshare knob: custom ESP-IDF
firmware by Lutz that controls a Loewe amplifier, miniDSP, LG TV and WiiM
directly, without Home Assistant. Its documentation (V0.91, December 2026)
has no code license, so only its ideas are used here, not its code. Credit
it in the published guide.

### Volume

- **Never replay a backlog of detents.** It keeps one volume command
  queued and drops extra detents. Here, the knob adds up detents and sends
  one turn about every 200 ms. The blueprint waits for each turn to be
  reported by the speakers before the next (slow Echos lost turns when
  each started from a stale volume), and from 0.11 the knob sends its next
  turn only after the last is confirmed, adding up detents meanwhile.
- **Show the volume the speakers report,** not a guess. The screen's volume
  comes from Home Assistant after each change.
- **Echos have 30 volume levels** (owner test, 2026-12-21). Pressing
  volume up on an Echo Dot read 23, 27, 30, 33% in Home Assistant, and on
  an Echo Studio 27, 30, 33%: steps of 1/30. 2% clicks fell between them,
  so the blueprint now moves an Alexa speaker one level per click, snapped.
  The knob's 30 detents per turn match: a full turn is 0 to 100%. Echos in
  a pair or group report the same level after a press.
- **Echo volume through Spotify** when Spotify plays on the Echo, like the
  Spotify app: Alexa's route goes through Amazon (1 to 2 s). A first try
  felt slow; causes found and fixed: the blueprint waited 2 s for an exact
  level the Echo never reports (it rounds), holding up later turns and
  taps, and Spotify's 30 s polling undid a pause on the knob. Now it reads
  Spotify right after a change or a tap. To test again with the owner.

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

## Firmware 0.8 (review)

- No web page or web upload; `dashboard_import` so the knob can be adopted
  with its own keys. See [Security](SECURITY.md).
- Gesture, battery, settings-layout and color logic moved to
  `knob_logic.h`, with native unit tests.
- Blueprint ignores position-only player updates (they could push out
  knob turns).

## Firmware 0.9 (updates from GitHub)

- Standard firmware updates itself through Home Assistant: an `update`
  entity checks `firmware/volume-knob.manifest.json` on GitHub Pages every
  6 hours and installs over HTTPS with the certificate checked and an MD5.
- No network upload port in the standard firmware (`platform: esphome`
  removed), so nothing on the network can flash it.
- Optional "extra secure" setup (own API key, encrypted upload port, no
  GitHub updater): `esphome/volume-knob-secure.example.yaml` and
  `docs/SECURITY.md`.
- The site has an ESP Web Tools Install button using the same manifest.
- Found while testing: the ESPHome Builder runs out of memory on a 2 GB
  Home Assistant, which is why the standard path needs no build at all.

## Firmware 0.9.1 (no setup hotspot)

- Removed the setup hotspot and `captive_portal`. Testing 0.9 showed
  ESPHome's captive portal always brings its own firmware upload
  (`ota.web_server`), so 0.8's "no web upload" didn't cover the hotspot.
  Wi-Fi is now set and changed over USB (Improv serial). A test keeps the
  hotspot out.

## Firmware 0.10 (tester prep)

- Album art needs no setup: with `ha_url` empty (the new default), the
  knob downloads from the connected Home Assistant's address on port 8123
  (`knob_net.h`, `knob::art_url` with tests). The blueprint has an optional
  "Home Assistant URL for album art" that sends full URLs instead.
- Wi-Fi setup over Bluetooth (`improv_ble`) while the knob has no Wi-Fi,
  allowed by a tap on the screen ("No Wi-Fi. Tap to allow setup").
- A GitHub bug-report form asking for firmware version, setup, speakers,
  traces and logs.
- Tested on the owner's knob (2026-12-20): installed over USB; album art
  downloaded from the connected Home Assistant with no setup; then the
  site's Install button (with erase) flashed 0.10.0, Wi-Fi was skipped, and
  Home Assistant's Improv via BLE discovery set the Wi-Fi after a tap on
  the knob. The knob rejoined Home Assistant on its own.
