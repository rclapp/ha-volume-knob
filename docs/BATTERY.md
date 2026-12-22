# Battery life

What we've measured on one knob (GUITION JC3636K518C-I-YR1, built-in
battery), and what drains it.

**Short version:** the knob has a second chip that never sleeps as shipped.
Until it's put to sleep, a charge lasts about 3½ hours in use, or about a
night with the knob asleep. [Putting it to sleep](#put-the-second-chip-to-sleep)
is a one-time step in your browser. We're measuring how much it helps.

## Results

### Test 1: second chip running, as shipped

| Test | Firmware | Start | End | Time | Drain |
| --- | --- | --- | --- | --- | --- |
| In use: Wi-Fi on, normal use and testing | 0.12 and earlier | about 4.0 V, full | 3.40 V, empty (died at 2.56 V soon after) | about 3½ hours | about 30% an hour |
| Asleep overnight: main chip in deep sleep, screen off | 1.0 test build | 4.02 V, full | 3.45 V, about 4% | 8 h 43 min | about 11% an hour |

An ESP32-S3 in deep sleep should use next to nothing, so the second row
means something else on the board stays on.

### Test 2: second chip asleep

| Test | Firmware | Start | End | Time | Drain |
| --- | --- | --- | --- | --- | --- |
| Asleep overnight | 1.0 test build | *to be measured* | | | |
| In use | 1.0 test build | *to be measured* | | | |

### Charging

From about 3.39 V (empty) to 3.80 V (about half) in 41 minutes on USB, with
the knob awake. The top half is slower. Charging while the knob is in deep
sleep hasn't been tested on its own yet.

### How we measure

- From the `Battery voltage` sensor in Home Assistant, a 30 second average.
  Percentages come from the voltage, scaled to how this knob actually
  drains: 4.0 V is full with the knob running, 3.4 V is empty.
- Unplugged at the start, and read again after the knob wakes at the end.
- One knob and only a run or two of each, so treat the numbers as a guide. Yours
  will differ with Wi-Fi signal, brightness and use. Reports are welcome.

## Why the second chip matters

| Chip | Job | When the knob sleeps |
| --- | --- | --- |
| ESP32-S3 | The screen, dial, touch and Wi-Fi: this project's firmware | Sleeps |
| ESP32 (ESP32-U4WDH) | The factory firmware's Bluetooth audio, unused here | Keeps running |

The ESP32-S3 can't turn the other chip off, or update it. The second chip's
enable pin is wired permanently on, and the only link between the two is a
serial line that isn't the one its built-in loader listens on. So its
firmware can only be changed over USB, with the plug
[the other way up](../README.md#two-chips-one-usb-port).

The second chip is our best explanation for the overnight drain. Test 2
will show whether it's the whole story.

## Put the second chip to sleep

A tiny program ([`second-chip/sleep.yaml`](../second-chip/sleep.yaml)) that
goes into deep sleep as soon as the chip starts, for good. You lose only
the factory Bluetooth audio, which this project doesn't use, and you can
put it back.

### In your browser

1. Plug the knob into a computer with a USB-A to USB-C cable and open the
   [install page](https://rclapp.github.io/ha-volume-knob/#try-it) in Chrome
   or Edge.
2. Under **Step 2**, tick the box and click **Put the second chip to sleep**.
   If the plug is the wrong way up, the page says so: turn it over and click
   again.
3. When it's done, unplug the knob.

This replaces the chip's factory Bluetooth audio firmware. Nobody publishes a
copy of it, so if you might want it back, use the command line below, which
makes a backup first.

You only do this once. Updates to the knob's own firmware don't touch the
second chip.

### From the command line, with a backup

You need a Mac or Linux computer, a USB-A to USB-C cable, and:

```bash
pip install esphome esptool
git clone https://github.com/rclapp/ha-volume-knob
cd ha-volume-knob
```

1. **Build it:**

   ```bash
   esphome compile second-chip/sleep.yaml
   ```

2. **Plug in the knob so the computer sees the second chip.** Its port is
   usually `/dev/cu.usbserial-…` on a Mac and `/dev/ttyUSB0` on Linux. Then
   check, with your port:

   ```bash
   second-chip/second_chip.sh check /dev/cu.usbserial-10
   ```

   It must say **ESP32-U4WDH**. If it finds an ESP32-S3, or no port, unplug,
   turn the USB-C plug over and try again.

3. **Back up the factory firmware** (about 7 minutes). There's no download
   of it to fall back on. The script checks the copy against the chip:

   ```bash
   second-chip/second_chip.sh backup /dev/cu.usbserial-10 ~/knob-second-chip-backup
   ```

4. **Load the sleep program.** It won't start without a good backup:

   ```bash
   second-chip/second_chip.sh sleep /dev/cu.usbserial-10 ~/knob-second-chip-backup
   ```

To go back to the factory Bluetooth audio firmware:

```bash
second-chip/second_chip.sh restore /dev/cu.usbserial-10 ~/knob-second-chip-backup
```

## Until then

- The switch on the side turns the whole knob off, both chips included.
- Or keep it on USB when you're not carrying it around.
