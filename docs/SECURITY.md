# Security

The knob is a small computer on your Wi-Fi that Home Assistant talks to.
This page says what it exposes, who could reach it, and how to lock it
down.

There are two setups. **Standard** is what the site's Install button
flashes, and is right for most people. **Extra secure** adds your own
encryption key and is optional.

## Who can reach the knob

| From | Standard | Extra secure |
| --- | --- | --- |
| The internet | No. Nothing opens a port to the internet. The knob only fetches update information from GitHub Pages. | No. No GitHub updater either. |
| A device on your Wi-Fi | Its ESPHome API (port 6053), unencrypted. **No upload port.** | Its API, encrypted with your key, and an encrypted upload port (3232). |
| Someone near your home, not on your Wi-Fi | Only while the knob has no Wi-Fi: it offers Wi-Fi setup over Bluetooth, but accepts a network only after someone taps the knob. No setup hotspot. | Same. |

## What's protected

| Risk | Standard | Extra secure |
| --- | --- | --- |
| Someone flashes their own firmware over the network | **Blocked.** No web upload and no upload port. | **Blocked** without your key. |
| Someone serves the knob a fake update | **Blocked.** Updates come only from `https://rclapp.github.io/ha-volume-knob/`, the certificate is checked, and the firmware must match the manifest's checksum. | No GitHub updates at all. |
| Someone on your Wi-Fi controls the knob or reads its sensors | Possible: they could change what its screen shows, or read battery, signal and uptime. It controls nothing else in your home. | **Blocked:** encrypted with your key. |
| Someone listens to Home Assistant ↔ knob traffic | Possible: speaker names, song titles, album art paths. | **Blocked.** |
| Someone with the knob in hand flashes it over USB | Possible, as with any ESP32 board. | Same. |

**What you trust in the standard setup:** this GitHub repository. Whoever
can publish to `main` can ship firmware to standard knobs (or to `beta`,
for knobs on the beta channel). Only the owner
can, and every change is public in the commit history.

## Extra secure setup

Your own encryption key: only your Home Assistant can talk to the knob,
the traffic is encrypted, and updates come from your own builds. The
GitHub updater is removed, because it installs the standard firmware,
which doesn't have your key. You can also set `ha_url` for album art, if needed.

You need either a computer with ESPHome, or the ESPHome Builder add-on on
a Home Assistant with about 4 GB of RAM or more (on 2 GB boxes the build
runs out of memory and can take other add-ons down with it).

### On a computer

1. Install ESPHome (`pip install esphome`) and clone this repository.
2. Copy `esphome/volume-knob-secure.example.yaml` to
   `esphome/volume-knob.local.yaml` (git-ignored).
3. Create `esphome/secrets.yaml` (git-ignored):

   ```yaml
   api_encryption_key: "paste the output of: openssl rand -base64 32"
   ```

4. Build and install, over USB the first time, or over Wi-Fi once the
   knob runs a build with your key:

   ```bash
   esphome -s ha_url http://<home-assistant-ip>:8123 run esphome/volume-knob.local.yaml
   ```

5. Home Assistant asks for the key for **Volume Knob**: paste the same key.

Keep `secrets.yaml`: every later build needs the same key.

### In the ESPHome Builder

1. Open the Builder. The knob shows up with **Take control** (older
   versions: **Adopt**); click it.
2. Click **Edit** on the knob and replace its config with this, then
   **Save**:

   ```yaml
   substitutions:
     name: volume-knob
     friendly_name: Volume Knob
     ha_url: ""   # empty: the connected Home Assistant on port 8123

   packages:
     rclapp.volume-knob: github://rclapp/ha-volume-knob/esphome/volume-knob.yaml@main

   esphome:
     name: ${name}
     name_add_mac_suffix: false
     friendly_name: ${friendly_name}

   api:
     encryption:
       key: !secret volume_knob_api_key

   ota:
     - platform: esphome
       encryption: {}
     - id: !remove github_ota

   update:
     - id: !remove github_update

   select:
     - id: !remove update_channel

   button:
     - id: !remove update_check
     - id: !remove update_install

   wifi:
     ssid: !secret wifi_ssid
     password: !secret wifi_password
   ```

3. Under **Secrets** (top right), make sure these exist with your values:

   ```yaml
   wifi_ssid: "your Wi-Fi name"
   wifi_password: "your Wi-Fi password"
   volume_knob_api_key: "paste the output of: openssl rand -base64 32"
   ```

4. The standard firmware has no upload port, so install the first time
   with **Install → Plug into this computer** (USB), or **Manual
   download** and flash the file from the
   [ESPHome Web](https://web.esphome.io) page. After that,
   **Install → Wirelessly** works.
5. Home Assistant asks for the key for **Volume Knob**: paste the same key.

### Going back to standard

Click **Install the knob** on the [project site](https://rclapp.github.io/ha-volume-knob/#try-it)
over USB. In Home Assistant, reconfigure the knob and leave the key empty.

## Changing Wi-Fi

There's no setup hotspot: ESPHome's hotspot page includes a firmware
upload, which anyone nearby could use while the hotspot is up. Instead,
firmware 0.10 and later offer Wi-Fi setup over Bluetooth (Improv), with a
tap on the knob to allow it:

1. When the knob loses its Wi-Fi for about a minute (a new router, a new
   password), it says **No Wi-Fi. Tap to allow setup**.
2. Tap the screen. For the next 2 minutes it accepts a new network.
3. On your phone, open [improv-wifi.com](https://www.improv-wifi.com) in
   Chrome (Android or a computer), or use Home Assistant: it finds the
   knob under **Settings → Devices & services** as an **Improv via BLE**
   discovery if it has Bluetooth. Pick your network and enter its password.

Bluetooth setup is only offered while the knob has no Wi-Fi, and it only
changes which network the knob joins; it can't install firmware. Without
the tap, nobody can set the network, even from right outside.

Over USB also works: plug the knob into a computer, open the
[project site](https://rclapp.github.io/ha-volume-knob/#try-it) in Chrome
or Edge, click **Install the knob**, and choose **Change Wi-Fi**.

## What the knob sends and fetches

- **To Home Assistant:** button and dial events, and its sensors (battery
  voltage, Wi-Fi signal, uptime, IP address).
- **From Home Assistant:** speaker names, volume, song title and artist,
  and the album art path.
- **Album art** is fetched from Home Assistant's media proxy over HTTP on
  your network. The path carries a short-lived access token for that one
  picture, which someone watching your Wi-Fi could see and reuse for that
  picture. An `https://` address avoids that, but needs a certificate the
  knob trusts (a public one, such as Let's Encrypt); a self-signed one
  won't load.
- **Update checks:** every 6 hours the standard firmware fetches
  `firmware/volume-knob.manifest.json` (or `firmware/beta/`, on the beta
  channel) from GitHub Pages over HTTPS. GitHub
  sees the knob's public IP address, as for any web request.
- **Nothing else:** no analytics, no accounts, no cloud service.

## Building from source

The shared config (`esphome/volume-knob.yaml`) contains no secrets. Keys
live only in the git-ignored `esphome/secrets.yaml` and
`esphome/*.local.yaml`; see [Extra secure setup](#extra-secure-setup).

## Reporting a problem

Please report security issues privately, through GitHub's
[private vulnerability reporting](https://github.com/rclapp/ha-volume-knob/security/advisories/new)
for this repository, rather than in a public issue.

## Review history

- [December 2026 code and security review](reviews/2026-12-20-review.md).
