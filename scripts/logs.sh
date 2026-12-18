#!/usr/bin/env bash
# Read ESPHome serial logs over USB (UART0, 115200 baud).
#
# On this board's CH340C wiring DTR drives IO9 (boot strap) and RTS drives EN.
# A plain port open asserts both, holding the ESP32-C3 in download mode. Open
# with DTR/RTS deasserted and pulse EN once so the app always runs.
#
# Usage: scripts/logs.sh [port]
set -euo pipefail

PY="${PYTHON:-python3}"
SERIAL_PORT="${1:-}"

if [[ -z "$SERIAL_PORT" ]]; then
  SERIAL_PORT=$(ls /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null | head -1 || true)
fi
if [[ -z "$SERIAL_PORT" ]]; then
  echo "No serial port found. Pass: $0 /dev/cu.usbserial-XXXX" >&2
  exit 1
fi

"$PY" - "$SERIAL_PORT" <<'EOF'
import sys, time
import serial

port = sys.argv[1]
s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.2
# DTR = IO9 (boot strap), RTS = EN. Deassert both, then pulse EN to boot.
s.dtr = False
s.rts = True
s.open()
time.sleep(0.1)
s.rts = False
print(f"Listening on {port} @ 115200 (Ctrl-C to exit)")
try:
    while True:
        data = s.read(4096)
        if data:
            sys.stdout.write(data.decode("utf-8", errors="replace"))
            sys.stdout.flush()
except KeyboardInterrupt:
    pass
finally:
    s.close()
EOF
