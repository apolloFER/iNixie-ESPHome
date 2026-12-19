#!/usr/bin/env bash
# First-time serial flash of the firmware (ESP32-C3, 4 MB flash).
#
# Uses `esptool` from PATH (pip install esptool). The clock has no BOOT button:
# esptool's default reset toggles the CH340C DTR/RTS lines to enter download
# mode. If that fails, short GPIO9 (SCK) to GND, power-cycle, release when
# esptool reports "Connected".
#
# Usage: scripts/flash.sh [port] [image]
# Default image: build/inixie/build/firmware.factory.bin
set -euo pipefail

BAUD="${ESPHOME_FLASH_BAUD:-115200}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

PORT="${1:-}"
IMAGE="${2:-$ROOT/build/inixie/build/firmware.factory.bin}"

if ! command -v esptool >/dev/null 2>&1 && ! command -v esptool.py >/dev/null 2>&1; then
  echo "esptool not found. Install with: pip install esptool" >&2
  exit 1
fi
ESPTOOL="$(command -v esptool || command -v esptool.py)"

if [[ ! -f "$IMAGE" && -f "$ROOT/build/inixie-clock.factory.bin" ]]; then
  IMAGE="$ROOT/build/inixie-clock.factory.bin"
fi
if [[ ! -f "$IMAGE" ]]; then
  echo "Factory image not found. Run scripts/build.sh first." >&2
  exit 1
fi

if [[ -z "$PORT" ]]; then
  PORT=$(ls /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null | head -1 || true)
fi
if [[ -z "$PORT" ]]; then
  echo "No serial port found. Pass the port: $0 /dev/cu.usbserial-XXXX" >&2
  exit 1
fi

echo "Flashing $IMAGE -> $PORT at $BAUD baud"
"$ESPTOOL" --chip esp32c3 --port "$PORT" --baud "$BAUD" \
  --before default-reset --after hard-reset \
  write-flash --flash-size 4MB 0x0 "$IMAGE"
echo "Flashed. Device reboots into ESPHome."
echo "First boot: join Wi-Fi 'iNixie Setup' (password 'inixie-setup') to configure your network."
