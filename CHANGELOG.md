# What's new

New firmware shows up in Home Assistant under **Settings → System →
Updates**. The blueprint is updated separately: **Settings → Automations &
scenes → Blueprints → Rotary volume knob → ⋮ → Re-import blueprint**.

## 1.1.0-beta.8

- **The wake-up screen draws less** while Home Assistant connects, so it
  doesn't hold the connection up.

## 1.1.0-beta.7

- **A wake-up screen.** The main screen used to come up before it could do
  anything. Now a light circles while the knob connects. When Home Assistant
  answers, the ring closes, the house grows with it, and your music is there.
- If connecting takes over 4 seconds it says what it's waiting for. After 10
  it shows the main screen anyway.
- **Turn it awake:** clicks made while the knob is connecting now count, up
  to 5 of them.

## 1.1.0-beta.6

- **Faster wake-up, part 2.** After sleep the knob reuses the network address
  it had, instead of waiting for the router to hand it out again. If Home
  Assistant doesn't answer on it, the knob asks the router after all.

## 1.1.0-beta.5

- **Wi-Fi steps** on the device page shows how the last connection went, step
  by step with times, to find out why some starts are slow.
- **Go to sleep** on the device page puts the knob into deep sleep right away.
  Turn or touch it to wake it. On USB power it stays awake.

## 1.1.0-beta.4

- **Wi-Fi access point** on the device page shows which access point the knob
  is on, and its channel. In a mesh, that tells you if it's a distant one.

## 1.1.0-beta.3

- **Faster wake-up.** The knob goes straight to the Wi-Fi access point it
  used last instead of searching first. If that one is gone, it searches as
  before. If the signal is weak, it looks for a closer one.
- The first start after this update is still a normal one. Compare **Wake
  timing** from the second start on.

## 1.1.0-beta.2

- Nothing new on the knob. This one tested updating over the air.

## 1.1.0

### New

- **A wake-up screen** while the knob connects, instead of a main screen that
  can't do anything yet. Turns made meanwhile count.
- **Stable or beta updates.** Choose **Update channel** on the knob's device
  page in Home Assistant. Stable is the default. **Check for updates** and
  **Install channel version** are there too.
- **Wake timing** on the device page shows how long the knob took to start.
- **Wi-Fi access point** and **Wi-Fi steps** there show where the knob is
  connected and how that went.
- **Go to sleep** on the device page puts the knob to sleep right away.

### Better

- **Faster wake-up:** it remembers the Wi-Fi access point and the network
  address it had.
- **The knob stays awake while music plays,** so you can skip a song right
  away. The screen still turns off. After 4 hours without a touch, or with
  the battery under 20%, it sleeps anyway.
- **It sleeps an hour after the last touch or the end of the music,** instead
  of 15 minutes. A knob still on 15 minutes moves to 1 hour with this update;
  change it back under Settings → Display & power → Knob sleeps.

## 1.0.0

**Re-import the blueprint with this one.** The new features need both.

### New

- **Pick a speaker from cards.** Tap the speaker's name and turn. Rest on a
  card to select it, or hold to bring the music along.
- **Jump to a spot in the song.** Tap the progress bar, turn to the time you
  want and stop.
- **Sleep timer.** Hold the clock and pick 5 to 120 minutes. The music fades
  out, stops, and the volume goes back to where it was.
- **Big album art.** The cover fills the screen while music plays. Turning
  and swiping work right on it.
- **Deep sleep on battery** after 15 minutes idle (Settings → Display &
  power). A turn, a touch or plugging it in wakes it.
- **Low battery warning,** and the knob turns itself off before the battery
  is too empty.
- **Put the second chip to sleep from the browser.** The board has a second
  chip that never stops running. If you use the knob on battery, do
  [this once](docs/BATTERY.md#put-the-second-chip-to-sleep).

### Better

- Moving music with a hold tries again when Spotify refuses the first time.
- Taps react at once, and a quick tap no longer gets lost while the screen
  redraws.
- Vibration is softer, with three strengths.
- Going back to a speaker or a recent song shows its cover right away.
- The knob looks for a stronger access point when its signal gets weak.
- The install page tells you when the USB plug is the wrong way up.

### Fixed

- An Echo's old song could show on a speaker that wasn't playing it.
- An Alexa group could play without showing a title or cover.
- A favorite could play the one next to it when Spotify reordered the list.

## 0.12.0

- Hold to move the music to the selected speaker.
- Favorites: your own list and your Spotify playlists.
- One click is one volume level on an Echo.
- Two light ticks and "Charging" when you plug it in.

## 0.11.0

- Battery meter, a Display page and a vibration switch for each action.
- Play and pause animate as soon as you tap.
- Fast turns no longer lose clicks.
