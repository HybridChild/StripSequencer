#!/usr/bin/env bash
# Measure what Strip::render() costs on a board, in RGB and in RGBW: build the
# two images, flash each, and read the table it prints from the console.
#
#   tools/frame_cost/frame_cost.sh                       # on the Nucleo-H753ZI
#   tools/frame_cost/frame_cost.sh -b nucleo_f072rb      # on another board
#
# The tables go to stdout and progress to stderr, so redirecting the output
# writes a report, as those in reports/ are. With a second board, add its tables
# alone, which is what --more prints:
#
#   tools/frame_cost/frame_cost.sh > reports/frame-cost-<version>.md
#   tools/frame_cost/frame_cost.sh -b nucleo_f072rb --more >> reports/frame-cost-<version>.md
#
# One ST-LINK at a time, as for scripts/console.sh: with two attached, nothing
# says which console belongs to which board.
#
# ZEPHYR_WORKSPACE= names the workspace, as for scripts/sample-build.sh.
set -euo pipefail

WORKSPACE="${ZEPHYR_WORKSPACE:-$HOME/zephyr-workspace}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SCRIPT_DIR/../.." && pwd)"

BOARD=nucleo_h753zi
HEADER=1
while [[ $# -gt 0 ]]; do
    case "$1" in
    -b)     BOARD="${2:?-b needs a board.}"; shift 2 ;;
    --more) HEADER=0; shift ;;
    *)      echo "Unknown argument '$1'." >&2; exit 1 ;;
    esac
done

# The console's port, found as scripts/console.sh finds it.
shopt -s nullglob
PORTS=(/dev/cu.usbmodem* /dev/serial/by-id/usb-STMicroelectronics_*[Ss][Tt][Ll][Ii][Nn][Kk]*)
shopt -u nullglob
if (( ${#PORTS[@]} != 1 )); then
    echo "Expected one ST-LINK, found ${#PORTS[@]}." >&2
    exit 1
fi

# Side by side, since each has a tree of its own.
LOGS="$(mktemp -d)"
trap 'rm -rf "$LOGS"' EXIT
echo "building $BOARD ..." >&2
"$REPO/scripts/sample-build.sh" frame_cost -b "$BOARD" --rgb > "$LOGS/rgb" 2>&1 & RGB=$!
"$REPO/scripts/sample-build.sh" frame_cost -b "$BOARD" > "$LOGS/rgbw" 2>&1 & RGBW=$!
wait "$RGB" || { cat "$LOGS/rgb" >&2; exit 1; }
wait "$RGBW" || { cat "$LOGS/rgbw" >&2; exit 1; }

if (( HEADER )); then
    cat <<'MD'
# Frame cost

What one `Strip::render()` over 60 pixels takes, in CPU cycles. [`tools/frame_cost/`](../tools/frame_cost/README.md) wrote this and says what each scenario does.
MD
fi

# measure <RGB|RGBW> <flash arguments...>: flash an image and print its table.
#
# The port is opened before the flash, because the table is out within a moment
# of the reset that ends it. What the image already on the board prints until
# then is dropped: a table counts from the last heading, and only if that heading
# names this board and these channels.
#
# Python with pyserial, both of which the Zephyr workspace has, because macOS
# resets a port's speed when stty closes it.
measure() {
    local channels="$1"
    shift
    echo "measuring $BOARD, $channels ..." >&2
    "$WORKSPACE/.venv/bin/python" - "${PORTS[0]}" "## $BOARD, $channels" \
        "$REPO/scripts/sample-flash.sh" frame_cost -b "$BOARD" "$@" <<'PY'
import subprocess, sys, time

import serial

port, heading, *flash = sys.argv[1:]
with serial.Serial(port, 115200, timeout=0.2) as console:
    console.reset_input_buffer()
    done = subprocess.run(flash, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if done.returncode:
        sys.exit(done.stdout)
    text, deadline = "", time.monotonic() + 20
    while time.monotonic() < deadline:
        text += console.read(4096).decode(errors="replace").replace("\r", "")
        _, found, table = text.rpartition(heading + "\n")
        if found and "frame_cost: done\n" in table:
            print("\n" + heading + "\n" + table.split("frame_cost: done\n")[0].rstrip())
            break
    else:
        sys.exit(f"No table for '{heading}' within 20 s. The console said:\n{text}")
PY
}

measure RGB --rgb
measure RGBW
