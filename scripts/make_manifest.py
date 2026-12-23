#!/usr/bin/env python3
"""Write the firmware manifest that the knob and the browser installer read.

One JSON file serves both:
- ESPHome's `update: platform: http_request` reads builds[].ota (path, md5)
  to offer and install updates from Home Assistant.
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


def project_version(config_text: str) -> str:
    m = re.search(r'^\s+version:\s*"?([0-9][^"\s]*)"?\s*$', config_text, re.M)
    if not m:
        raise ValueError("no project version in the config")
    return m.group(1)


def build_manifest(version: str, factory_name: str, ota_name: str, ota_bytes: bytes) -> dict:
    # A beta's notes are on its own branch until it is released.
    branch = "beta" if "-beta" in version else "main"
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
                    "summary": f"Volume Knob {version}",
                    "release_url": f"https://github.com/rclapp/ha-volume-knob/blob/{branch}/CHANGELOG.md",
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
    manifest = build_manifest(version, os.path.basename(factory), os.path.basename(ota), ota_bytes)
    with open(out, "w") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    print(f"{out}: version {version}, md5 {manifest['builds'][0]['ota']['md5']}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
