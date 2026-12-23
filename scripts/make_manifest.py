#!/usr/bin/env python3
"""Write the firmware manifest that the knob and the browser installer read.

One JSON file serves both:
- ESPHome's `update: platform: http_request` reads builds[].ota (path, md5)
  to offer and install updates from Home Assistant. Its "summary" is what
  Home Assistant shows as the release notes: this version's part of
  CHANGELOG.md.
- ESP Web Tools (the Install button on the site) reads builds[].parts to
  flash a new knob over USB.

Usage: make_manifest.py <config.yaml> <factory.bin> <ota.bin> <out.json>
Paths in the manifest are relative to it, so all files go in one folder.
"""
import hashlib
import json
import os
import re
import sys
from pathlib import Path

REPO = "https://github.com/rclapp/ha-volume-knob"
CHANGELOG = Path(__file__).resolve().parent.parent / "CHANGELOG.md"
# The knob holds the notes in memory and sends them in one message.
NOTES_MAX_BYTES = 4000


def project_version(config_text: str) -> str:
    m = re.search(r'^\s+version:\s*"?([0-9][^"\s]*)"?\s*$', config_text, re.M)
    if not m:
        raise ValueError("no project version in the config")
    return m.group(1)


def branch_of(version: str) -> str:
    # A beta's notes are on its own branch until it is released.
    return "beta" if "-beta" in version else "main"


def section(changelog: str, version: str) -> str:
    m = re.search(rf"^## {re.escape(version)}\n(.*?)(?=^## |\Z)", changelog, re.M | re.S)
    if not m or not m.group(1).strip():
        raise ValueError(f"CHANGELOG.md has no notes under '## {version}'")
    return m.group(1).strip()


def release_notes(changelog: str, version: str) -> str:
    """This version's changelog as Home Assistant should show it.

    A beta gets its own part first, then everything on the way to the release.
    """
    notes = section(changelog, version)
    if "-" in version:
        notes = f"### In this beta\n\n{notes}\n\n{section(changelog, version.split('-')[0])}"
    # One line per paragraph or bullet, so lines don't break mid-sentence.
    notes = re.sub(r"(?<=\S)\n[ ]*(?![-#\s])", " ", notes)
    # Links within the project need a full address outside GitHub.
    notes = re.sub(r"\]\((?!https?://)", f"]({REPO}/blob/{branch_of(version)}/", notes)
    size = len(notes.encode())
    if size > NOTES_MAX_BYTES:
        raise ValueError(f"notes for {version} are {size} bytes, over {NOTES_MAX_BYTES}")
    return notes


def build_manifest(version: str, factory_name: str, ota_name: str, ota_bytes: bytes, notes: str = "") -> dict:
    # GitHub's anchor for "## 1.2.3-beta.4" is "123-beta4".
    anchor = version.replace(".", "")
    return {
        "name": "Volume Knob",
        "version": version,
        "home_assistant_domain": "esphome",
        "new_install_prompt_erase": True,
        "builds": [
            {
                "chipFamily": "ESP32-S3",
                "parts": [{"path": factory_name, "offset": 0}],
                "ota": {
                    "path": ota_name,
                    "md5": hashlib.md5(ota_bytes).hexdigest(),
                    "summary": notes or f"Volume Knob {version}",
                    "release_url": f"{REPO}/blob/{branch_of(version)}/CHANGELOG.md#{anchor}",
                },
            }
        ],
    }


def main(argv: list[str]) -> int:
    config, factory, ota, out = argv[1:5]
    with open(config) as f:
        version = project_version(f.read())
    with open(ota, "rb") as f:
        ota_bytes = f.read()
    notes = release_notes(CHANGELOG.read_text(encoding="utf-8"), version)
    manifest = build_manifest(version, os.path.basename(factory), os.path.basename(ota), ota_bytes, notes)
    with open(out, "w") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    print(f"{out}: version {version}, md5 {manifest['builds'][0]['ota']['md5']}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
