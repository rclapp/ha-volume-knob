"""The firmware manifest the knob's updater and the site's installer read."""
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import make_manifest  # noqa: E402

CONFIG = ROOT / "esphome" / "volume-knob.yaml"


def test_reads_the_project_version_from_the_shared_config():
    v = make_manifest.project_version(CONFIG.read_text())
    assert re.fullmatch(r"\d+\.\d+\.\d+(-beta\.\d+)?", v)


def test_missing_version_is_an_error():
    with pytest.raises(ValueError):
        make_manifest.project_version("esphome:\n  name: x\n")


def test_manifest_has_what_esphome_update_needs():
    m = make_manifest.build_manifest("1.2.3", "f.bin", "o.bin", b"firmware")
    assert m["name"] and m["version"] == "1.2.3"
    (build,) = m["builds"]
    # ESPHome compares chipFamily to the firmware's variant string.
    assert build["chipFamily"] == "ESP32-S3"
    assert build["ota"]["path"] == "o.bin"
    assert build["ota"]["md5"] == hashlib.md5(b"firmware").hexdigest()


def test_manifest_has_what_the_browser_installer_needs():
    m = make_manifest.build_manifest("1.2.3", "f.bin", "o.bin", b"x")
    assert m["builds"][0]["parts"] == [{"path": "f.bin", "offset": 0}]


def test_firmware_points_at_the_published_manifest():
    text = CONFIG.read_text()
    assert "source: https://rclapp.github.io/ha-volume-knob/firmware/volume-knob.manifest.json" in text
    assert "verify_ssl: true" in text
    # No network upload port in the shared firmware.
    assert "platform: esphome" not in text.split("\nota:")[1].split("\n\n")[0]


def test_channels_match_what_is_published():
    base = "https://rclapp.github.io/ha-volume-knob/firmware/"
    header = (ROOT / "esphome" / "knob_update.h").read_text()
    urls = re.findall(r'"(https://[^"]+)"', header)
    assert sorted(urls) == [base + "beta/volume-knob.manifest.json", base + "volume-knob.manifest.json"]
    pages = (ROOT / ".github" / "workflows" / "pages.yml").read_text()
    assert "site/firmware/beta" in pages


def test_release_notes_link_follows_the_channel():
    def link(v):
        return make_manifest.build_manifest(v, "f", "o", b"x")["builds"][0]["ota"]["release_url"]

    assert "/blob/main/" in link("1.2.3") and "/blob/beta/" in link("1.2.3-beta.4")


NOTES = """# What's new

## 1.2.0-beta.2

- Only in
  beta two.

## 1.2.0

**Do this first.** It
matters.

### New

- See [the battery page](docs/BATTERY.md#x)
  or [the web](https://example.com/a).

## 1.1.0

- Old.
"""


def test_home_assistant_gets_this_versions_notes():
    assert make_manifest.release_notes(NOTES, "1.2.0") == (
        "**Do this first.** It matters.\n\n### New\n\n"
        "- See [the battery page](https://github.com/rclapp/ha-volume-knob/blob/main/docs/BATTERY.md#x)"
        " or [the web](https://example.com/a)."
    )


def test_a_beta_shows_its_own_notes_first():
    n = make_manifest.release_notes(NOTES, "1.2.0-beta.2")
    assert n.startswith("### In this beta\n\n- Only in beta two.\n\n**Do this first.**")
    assert "/blob/beta/docs/" in n and "Old" not in n


@pytest.mark.parametrize("version", ["1.2.0-beta.3", "9.9.9"])
def test_no_notes_is_an_error(version):
    with pytest.raises(ValueError):
        make_manifest.release_notes(NOTES, version)


def test_notes_too_long_for_the_knob_are_an_error():
    with pytest.raises(ValueError):
        make_manifest.release_notes("## 1.0.0\n\n" + "- word\n" * 2000, "1.0.0")


def test_command_line(tmp_path):
    (tmp_path / "f.bin").write_bytes(b"factory")
    (tmp_path / "o.bin").write_bytes(b"ota")
    out = tmp_path / "m.json"
    subprocess.run(
        [sys.executable, ROOT / "scripts" / "make_manifest.py", CONFIG,
         tmp_path / "f.bin", tmp_path / "o.bin", out],
        check=True, capture_output=True,
    )
    m = json.loads(out.read_text())
    assert m["builds"][0]["ota"]["md5"] == hashlib.md5(b"ota").hexdigest()
    # What Home Assistant shows: this version's real notes.
    v = make_manifest.project_version(CONFIG.read_text())
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    assert m["builds"][0]["ota"]["summary"] == make_manifest.release_notes(changelog, v)


@pytest.mark.parametrize("name", ["volume-knob.yaml", "volume-knob-hwcheck.yaml"])
def test_no_setup_hotspot(name):
    # ESPHome's captive portal brings a firmware upload page with it.
    text = (ROOT / "esphome" / name).read_text()
    assert "\ncaptive_portal:" not in text
    assert "\n  ap:" not in text
    assert "\nimprov_serial:" in text  # Wi-Fi is set over USB instead


def test_bluetooth_wifi_setup_needs_a_tap():
    # improv_ble with "authorizer: none" would let anyone nearby set the
    # knob's Wi-Fi while it's offline.
    text = CONFIG.read_text()
    block = text.split("\nimprov_ble:")[1].split("\n\n")[0]
    assert "authorizer: wifi_setup_allowed" in block
    assert "id: wifi_setup_allowed" in text


def test_wifi_reconnect_leaves_tap_to_allow():
    # If Wi-Fi comes back by itself while Bluetooth setup waits for a tap,
    # the knob must leave that mode, or every tap is swallowed by it.
    text = CONFIG.read_text()
    wifi = text.split("\nwifi:")[1].split("\nimprov_serial:")[0]
    assert "on_connect:" in wifi and "id(wifi_setup_waiting) = false" in wifi
    assert "id(wifi_setup_waiting) && wifi::global_wifi_component->is_connected()" in text


def test_each_install_button_only_fits_its_own_chip():
    # The USB plug's way up decides which chip the browser finds. The
    # installer refuses a chip that isn't in the manifest, so neither
    # program can end up on the wrong one.
    site = (ROOT / "site" / "index.html").read_text()
    assert 'manifest="firmware/volume-knob.manifest.json"' in site
    assert 'manifest="firmware/second-chip.manifest.json"' in site
    second = json.loads((ROOT / "second-chip" / "second-chip.manifest.json").read_text())
    assert [b["chipFamily"] for b in second["builds"]] == ["ESP32"]
    assert second["builds"][0]["parts"] == [{"path": "second-chip.bin", "offset": 0}]
    # It sleeps at once, so don't wait for Wi-Fi setup.
    assert second["new_install_improv_wait_time"] == 0
    knob = make_manifest.build_manifest("1.2.3", "f.bin", "o.bin", b"x")
    assert [b["chipFamily"] for b in knob["builds"]] == ["ESP32-S3"]


def test_installer_script_is_pinned():
    # It writes firmware and sees the Wi-Fi password: only a version we tried.
    site = (ROOT / "site" / "index.html").read_text()
    urls = re.findall(r'<script[^>]*src="([^"]+)"', site)
    assert urls and all(re.search(r"@\d+\.\d+\.\d+/", u) for u in urls)


def test_docs_link_to_the_install_section():
    assert 'id="try-it"' in (ROOT / "site" / "index.html").read_text()


def test_changelog_covers_this_version():
    v = make_manifest.project_version(CONFIG.read_text())
    v = v.split("-")[0]  # a beta is on the way to that version
    assert f"## {v}\n" in (ROOT / "CHANGELOG.md").read_text()
