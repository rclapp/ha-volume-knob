# Security

The knob is a small computer on your Wi-Fi that Home Assistant talks to.
This page says what it exposes, who could reach it, and how to lock it
down.

## Who can reach the knob

| From | Can reach it? |
| --- | --- |
| The internet | No. Nothing in the firmware opens a port to the internet or talks to cloud services. |
| A device on your Wi-Fi | Yes: its ESPHome API (port 6053) and update port (3232). |
| Someone near your home, not on your Wi-Fi | Only if the knob loses your Wi-Fi for about a minute (a router restart, say). It then opens a **"Volume Knob Setup"** hotspot, with no password, so it can be set up again. |

## What's protected, and how

| Risk | Without adoption | After adopting the knob |
| --- | --- | --- |
| Someone flashes their own firmware | Possible from your Wi-Fi, or through the setup hotspot | **Blocked:** updates need your knob's key |
| Someone controls the knob or reads its sensors | Possible from your Wi-Fi | **Blocked:** the API is encrypted with your knob's key |
| Someone listens to traffic between Home Assistant and the knob | Possible from your Wi-Fi | **Blocked:** encrypted |
| Someone joins the setup hotspot | Possible, while it's up | Still possible, but the firmware has no web page or upload, so all they can do is change which Wi-Fi network the knob joins. Your adopted config can add a hotspot password. |
| Firmware upload through a web page | Removed in firmware 0.8 | Removed |

**Adopting** means using **Adopt** in Home Assistant's ESPHome Builder
add-on after the first install. It writes your own config, which pulls
this project's firmware from GitHub and adds an API encryption key and an
update password unique to your knob, then installs it. From then on, only
your Home Assistant can talk to the knob or update it.

To add a password to the setup hotspot, add this to your adopted config:

```yaml
wifi:
  ap:
    password: !secret knob_ap_password
```

## What the knob sends and fetches

- **To Home Assistant:** button and dial events, and its sensors (battery
  voltage, Wi-Fi signal, uptime, IP address).
- **From Home Assistant:** speaker names, volume, song title and artist,
  and the album art path.
- **Album art** is fetched from Home Assistant's media proxy over HTTP on
  your network. The path carries a short-lived access token for that one
  picture, which someone watching your Wi-Fi could see and reuse for that
  picture. Use an `https://` `ha_url` if that matters to you; note the
  knob doesn't check the certificate.
- **Nothing else:** no analytics, no cloud.

## Building from source

The shared config (`esphome/volume-knob.yaml`) contains no secrets. For
your own builds outside the ESPHome Builder, put your keys in
`esphome/secrets.yaml` and a small `esphome/<name>.local.yaml` that
includes the shared config; both names are git-ignored:

```yaml
# esphome/my-knob.local.yaml
packages:
  knob: !include volume-knob.yaml
api:
  encryption:
    key: !secret api_encryption_key
ota:
  - platform: esphome
    encryption: {}   # updates use the API key
wifi:
  ap:
    password: !secret ap_password
```

Generate a key with `openssl rand -base64 32`.

## Reporting a problem

Please report security issues privately, through GitHub's
[private vulnerability reporting](https://github.com/rclapp/ha-volume-knob/security/advisories/new)
for this repository, rather than in a public issue.

## Review history

- [December 2026 code and security review](reviews/2026-12-20-review.md).
