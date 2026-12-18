#!/usr/bin/env bash
# Restore a full 4 MB flash backup taken with scripts/backup.sh.
#
# Usage: scripts/restore.sh <full-flash.bin> [port]
set -euo pipefail

BAUD="${ESPHOME_FLASH_BAUD:-115200}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if ! command -v esptool >/dev/null 2>&1 && ! command -v esptool.py >/dev/null 2>&1; then
  echo "esptool not found. Install with: pip install esptool" >&2
  exit 1
fi
ESPTOOL="$(command -v esptool || command -v esptool.py)"

IMAGE="${1:-}"
PORT="${2:-}"
if [[ -z "$IMAGE" || ! -f "$IMAGE" ]]; then
  echo "Usage: $0 <full-flash.bin> [port]" >&2
  exit 1
fi
if [[ -z "$PORT" ]]; then
  PORT=$(ls /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null | head -1 || true)
fi
if [[ -z "$PORT" ]]; then
  echo "No serial port found. Pass the port: $0 $IMAGE /dev/cu.usbserial-XXXX" >&2
  exit 1
fi

SIZE=$(stat -f%z "$IMAGE" 2>/dev/null || stat -c%s "$IMAGE")
if [[ "$SIZE" -ne 4194304 ]]; then
  echo "WARNING: $IMAGE is $SIZE bytes, expected 4194304 (4 MB full flash)." >&2
fi

echo "Restoring $IMAGE -> $PORT at $BAUD baud"
"$ESPTOOL" --chip esp32c3 --port "$PORT" --baud "$BAUD" \
  --before default-reset --after hard-reset \
  write-flash 0x0 "$IMAGE"
echo "Done. Clock should boot the restored firmware."
