#!/bin/bash
# Backs up, then puts to sleep, the knob's second chip (plain ESP32).
#   second-chip/second_chip.sh check   PORT          which chip is connected
#   second-chip/second_chip.sh backup  PORT DIR      save its 4 MB, checked against the chip
#   second-chip/second_chip.sh sleep   PORT DIR      load the sleep program
#   second-chip/second_chip.sh restore PORT DIR      put the factory firmware back
# Flip the USB-C plug to reach this chip. Needs esptool 5 (ESPTOOL=path). The knob's USB
# link drops data above 115200 baud, so the backup takes about 7 minutes.
set -euo pipefail
ESPTOOL=${ESPTOOL:-esptool}
cmd=${1:?check, backup, sleep or restore}; port=${2:?port}; dir=${3:-}
size=4194304

# --chip esp32 makes esptool stop if an ESP32-S3 answers.
et() { "$ESPTOOL" --chip esp32 --port "$port" --baud "${BAUD:-115200}" "$@"; }

have_backup() {
  local f="$dir/knob-factory-second-chip.bin"
  [ -f "$f" ] && [ "$(wc -c < "$f")" -eq $size ] &&
    (cd "$dir" && shasum -a 256 -c --status knob-factory-second-chip.sha256) ||
    { echo "No good backup in $dir: run backup first." >&2; exit 1; }
}

case $cmd in
  check) et flash-id ;;
  backup)
    : "${dir:?folder for the backup}"; mkdir -p "$dir"
    f="$dir/knob-factory-second-chip.bin"
    [ -e "$f" ] && { echo "$f already exists; not overwriting it." >&2; exit 1; }
    # Small pieces, since the link drops a few bytes now and then. Carries on
    # from an earlier try that stopped.
    step=131072
    touch "$f.part"
    start=$(wc -c < "$f.part")
    ((start % step == 0)) || { : > "$f.part"; start=0; }
    for ((at = start; at < size; at += step)); do
      for try in 1 2 3 4 5 6 7 8; do
        et read-flash $at $step "$f.piece" && break
        [ $try = 8 ] && { echo "Reading failed. Nothing was changed." >&2; exit 1; }
      done
      cat "$f.piece" >> "$f.part"
      echo "Read $((at + step)) of $size"
    done
    rm -f "$f.piece"
    # Compares with a checksum the chip works out itself.
    et verify-flash --flash-mode keep --flash-freq keep --flash-size keep 0 "$f.part" ||
      { rm "$f.part"; echo "The copy doesn't match the chip. Nothing was changed; try again." >&2; exit 1; }
    mv "$f.part" "$f"
    (cd "$dir" && shasum -a 256 knob-factory-second-chip.bin > knob-factory-second-chip.sha256)
    echo "Backup saved: $f" ;;
  sleep)
    bin=${4:-$(dirname "$0")/.esphome/build/knob-second-chip/build/firmware.factory.bin}
    : "${dir:?backup folder}"; have_backup
    [ -f "$bin" ] || { echo "Build it first: esphome compile second-chip/sleep.yaml" >&2; exit 1; }
    et write-flash 0 "$bin" ;;
  restore)
    : "${dir:?backup folder}"; have_backup
    et write-flash --flash-mode keep --flash-freq keep --flash-size keep 0 "$dir/knob-factory-second-chip.bin" ;;
  *) echo "check, backup, sleep or restore" >&2; exit 1 ;;
esac
