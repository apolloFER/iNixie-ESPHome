#!/usr/bin/env bash
# Host tests (no ESPHome/ESP-IDF needed): compiles the pure frame logic and
# the clock simulator with the host C++ compiler and runs the unit tests.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE"

CXX="${CXX:-c++}"
FLAGS="-std=c++20 -Wall -Wextra -Werror -O2"

"$CXX" $FLAGS test_nixie_frame.cpp -o test_nixie_frame
./test_nixie_frame

"$CXX" $FLAGS sim_clock.cpp -o sim_clock
echo
echo "Simulator (12:34:56, elapsed 10 s):"
./sim_clock 12 34 56 10000
echo
echo "Simulator (boot animation):"
./sim_clock 0 0 0 0

echo
echo "Simulator checks:"
# Frame for 12:34:56 with colon on (ss even) must decode back to 123456 + colon.
OUT="$(./sim_clock 12 34 56 10000)"
echo "$OUT"
echo "$OUT" | grep -q "decoded=\[123456 :\]" || { echo "sim clock decode mismatch" >&2; exit 1; }
OUT2="$(./sim_clock 12 34 55 10000)"
echo "$OUT2" | grep -q "decoded=\[123455\]" || { echo "sim clock odd-second mismatch" >&2; exit 1; }
OUT3="$(./sim_clock 0 0 0 0)"
echo "$OUT3" | grep -q "decoded=\[8-----\]" || { echo "boot animation step 1 mismatch" >&2; exit 1; }
echo "Simulator checks passed."
