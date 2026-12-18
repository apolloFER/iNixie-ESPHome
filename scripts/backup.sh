#!/usr/bin/env bash
# Full 4 MB flash backup (bootloader + partitions + app + NVS), read in chunks.
#
# Recommended before the first ESPHome flash so you can always return to the
# stock firmware. Reads 256 KB chunks at 115200 with retries (the CH340 link
# is not reliable at high baud or over one long read).
#
# Usage: scripts/backup.sh [port]
set -euo pipefail

BAUD="${ESPHOME_FLASH_BAUD:-115200}"
CHUNK_N=262144          # 256 KB
TOTAL_N=4194304         # 4 MB
RETRIES="${ESPHOME_BACKUP_RETRIES:-4}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if ! command -v esptool >/dev/null 2>&1 && ! command -v esptool.py >/dev/null 2>&1; then
  echo "esptool not found. Install with: pip install esptool" >&2
  exit 1
fi
ESPTOOL="$(command -v esptool || command -v esptool.py)"

PORT="${1:-}"
if [[ -z "$PORT" ]]; then
  PORT=$(ls /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null | head -1 || true)
fi
if [[ -z "$PORT" ]]; then
  echo "No serial port found. Pass the port: $0 /dev/cu.usbserial-XXXX" >&2
  exit 1
fi

OUT_DIR="$ROOT/backups"
mkdir -p "$OUT_DIR"
OUT="$OUT_DIR/full-flash-$(date +%Y%m%d-%H%M%S).bin"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/inixie-backup.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT

: > "$OUT"
offset=0
while [[ "$offset" -lt "$TOTAL_N" ]]; do
  printf -v off_hex '0x%X' "$offset"
  chunk_file="$TMP/chunk.bin"
  ok=0
  for attempt in $(seq 1 "$RETRIES"); do
    rm -f "$chunk_file"
    echo "Reading $off_hex (+$CHUNK_N) attempt $attempt/$RETRIES ..."
    if "$ESPTOOL" --chip esp32c3 --port "$PORT" --baud "$BAUD" \
        --before default-reset --after hard-reset \
        read-flash "$off_hex" "$CHUNK_N" "$chunk_file" >/dev/null 2>"$TMP/err.txt"; then
      size=$(stat -f%z "$chunk_file" 2>/dev/null || stat -c%s "$chunk_file")
      if [[ "$size" -eq "$CHUNK_N" ]]; then
        ok=1
        break
      fi
      echo "  short read: $size bytes (expected $CHUNK_N)" >&2
    else
      echo "  read failed: $(tail -1 "$TMP/err.txt")" >&2
    fi
  done
  if [[ "$ok" -ne 1 ]]; then
    echo "FAILED at offset $off_hex after $RETRIES attempts. Partial data not saved." >&2
    rm -f "$OUT"
    exit 1
  fi
  cat "$chunk_file" >> "$OUT"
  offset=$((offset + CHUNK_N))
  echo "  ok ($((offset * 100 / TOTAL_N))%)"
done

SIZE=$(stat -f%z "$OUT" 2>/dev/null || stat -c%s "$OUT")
if [[ "$SIZE" -ne "$TOTAL_N" ]]; then
  echo "WARNING: size is $SIZE, expected $TOTAL_N (4 MB)." >&2
  exit 1
fi
echo "Backup written: $OUT ($SIZE bytes)"
echo "SHA-256: $(shasum -a 256 "$OUT" | awk '{print $1}')"
echo "Restore with: scripts/restore.sh $OUT $PORT"
