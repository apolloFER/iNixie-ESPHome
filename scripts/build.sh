#!/usr/bin/env bash
# Build the clock firmware. Prefers a local `esphome`; falls back to Docker.
#
# Builds against the local components/ directory so uncommitted component
# changes are compiled (the YAML's default components_source fetches GitHub
# for adopted single-file configs).
#
# Output: build/inixie/build/firmware.factory.bin (serial) and firmware.ota.bin.
#
# Usage: scripts/build.sh [config]
# Environment:
#   PROJECT_VERSION   overrides the project_version substitution (release builds)
#   ESPHOME_IMAGE     Docker image to build with
#   ESPHOME_CACHE_DIR Docker toolchain cache (default ~/.cache/esphome-inixie)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CONFIG="${1:-inixie-clock.yaml}"
IMAGE="${ESPHOME_IMAGE:-ghcr.io/esphome/esphome:2026.12.1}"
EXTRA=()
if [[ -n "${PROJECT_VERSION:-}" ]]; then
  EXTRA+=(-s project_version "$PROJECT_VERSION")
fi

cd "$ROOT"

if command -v esphome >/dev/null 2>&1; then
  esphome -s components_source components ${EXTRA[@]+"${EXTRA[@]}"} compile "$CONFIG"
elif command -v docker >/dev/null 2>&1; then
  CACHE_DIR="${ESPHOME_CACHE_DIR:-$HOME/.cache/esphome-inixie}"
  mkdir -p "$CACHE_DIR" "$ROOT/build"
  docker run --rm \
    -v "$ROOT":/config \
    -v "$CACHE_DIR":/cache \
    -v "$ROOT/build":/build \
    "$IMAGE" \
    -s components_source components ${EXTRA[@]+"${EXTRA[@]}"} \
    compile "/config/$CONFIG"
else
  echo "Neither esphome nor docker found. Install ESPHome or Docker." >&2
  exit 1
fi
