#!/usr/bin/env bash
# Build the clock firmware. Prefers a local `esphome`; falls back to Docker.
#
# Output: build/inixie/build/firmware.factory.bin (serial) and firmware.ota.bin.
#
# Usage: scripts/build.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CONFIG="${1:-inixie-clock.yaml}"

cd "$ROOT"

if command -v esphome >/dev/null 2>&1; then
  esphome compile "$CONFIG"
elif command -v docker >/dev/null 2>&1; then
  CACHE_DIR="${ESPHOME_CACHE_DIR:-$HOME/.cache/esphome-inixie}"
  mkdir -p "$CACHE_DIR" "$ROOT/build"
  docker run --rm \
    -v "$ROOT":/config \
    -v "$CACHE_DIR":/cache \
    -v "$ROOT/build":/build \
    ghcr.io/esphome/esphome:latest \
    compile "/config/$CONFIG"
else
  echo "Neither esphome nor docker found. Install ESPHome or Docker." >&2
  exit 1
fi
