# iNixie ESPHome

ESPHome firmware for the **6-tube iNixie** nixie clock (ESP32-C3, 4 MB flash).

It replaces the vendor firmware with a fully local, Home Assistant-friendly
setup: accurate time from the onboard RTC plus NTP, quiet brightness PWM, an
auto-brightness light sensor, RGB backlight control, and a vibration-triggered
digit scramble.

## Features

- 6 nixie tubes + colon driven through a 64-bit shift register chain over SPI
- RX8025T RTC; NTP resyncs hourly and writes the time back to the RTC
- 20 kHz LEDC brightness PWM — silent, unlike the vendor's 300 Hz buzz
- LDR auto-brightness with manual override and a 40% minimum-duty floor
- Night mode: tubes blank and RGB off between configurable off/on times
  (`Night Mode` switch, `Night Off Time` / `Night On Time` entities in HA)
- 6 × WS2812 RGB LEDs (one under each tube), controlled from Home Assistant
- LIS3DH accelerometer: moving the clock scrambles the digits for ~2.5 s
- Boot animation, `HHMMSS` with 1 Hz blinking colon, date (`YYMMDD`) for the
  last 3 seconds of each minute
- Wi-Fi station + secured fallback AP, ESPHome API, OTA, safe mode
- Wi-Fi RSSI sensor (`WiFi Signal`, dBm) in Home Assistant for diagnostics

## Hardware

Tested on the 6-tube iNixie clock with an ESP32-C3-MINI module and CH340C
USB-C serial. See [docs/hardware.md](docs/hardware.md) for the full pin and
chip map.

| Function | Interface | Pin / address |
|---|---|---|
| Nixie tube shift registers | SPI mode 0 | SCK GPIO9, MOSI GPIO7, latch GPIO10 |
| Tube brightness | LEDC PWM 20 kHz | GPIO18 |
| RGB LEDs (6 × WS2812) | RMT | GPIO1 |
| LDR light sensor | ADC1 | GPIO0 |
| RTC RX8025T | I²C | 0x32 (SDA GPIO8, SCL GPIO2) |
| Accelerometer LIS3DH | I²C | 0x19 (WHO_AM_I 0x33) |
| Aux output | GPIO | GPIO19 |
| Serial console | UART0 | 115200 (CH340C) |

## Layout

```
inixie-clock.yaml          single firmware config
secrets.yaml.example       copy to secrets.yaml and fill in
components/
  nixie_tube/              display platform: 64-bit shift-register frame, bit table, colon
    nixie_frame.h          pure frame logic (host-testable)
  i2c_probe/               I2C scan + register dump (diagnostic)
scripts/
  backup.sh                full 4 MB flash backup (chunked, verified)
  restore.sh               restore a flash backup
  build.sh                 build via esphome or Docker
  flash.sh                 first serial flash (esptool)
  logs.sh                  serial log reader (handles CH340 DTR/RTS)
tests/
  run.sh                   host unit tests + display simulator
docs/hardware.md           hardware reference and findings
```

## Getting started

1. **Back up the clock first** so you can always return to the vendor firmware:

   ```
   scripts/backup.sh
   ```

   This reads the full 4 MB flash over USB (chunked at 115200 baud, ~7 min)
   into `backups/full-flash-<timestamp>.bin`. The clock has no BOOT button:
   esptool's default reset toggles the CH340C DTR/RTS lines. If it does not
   connect, short **GPIO9** to GND, power-cycle, and release when esptool
   reports `Connected`.

   **Tip:** remove the nixie tubes for the first flash and until the display
   works — the HV boost stays unloaded and nothing can be damaged by a wrong
   frame.

2. **Configure secrets**:

   ```
   cp secrets.yaml.example secrets.yaml
   ```

   Set `wifi_ssid`, `wifi_password`, the fallback `ap_ssid` / `ap_password`,
   and generate `api_encryption_key` with `openssl rand -base64 32`.
   Set `timezone` in `inixie-clock.yaml` (default `Europe/Zagreb`).

3. **Build**:

   ```
   scripts/build.sh
   ```

   Outputs `build/inixie/build/firmware.factory.bin` (serial) and
   `firmware.ota.bin` (OTA).

4. **First flash over USB serial**:

   ```
   scripts/flash.sh
   ```

   This writes the factory image at `0x0` (bootloader + partition table + app).
   The clock then boots into ESPHome, joins Wi-Fi, and appears in Home
   Assistant via the ESPHome integration.

5. **Updates** go over the air:

   ```
   esphome upload inixie-clock.yaml --device inixie.local
   ```

   (or *Install → Wirelessly* in the ESPHome dashboard). OTA uses TCP 3232
   and the API encryption key.

### Recovering

| Situation | Action |
|---|---|
| ESPHome boots but Wi-Fi/config is broken | `safe_mode` after 10 failed boots; re-flash over serial or OTA |
| Want the vendor firmware back | `scripts/restore.sh backups/full-flash-<stamp>.bin` |

Flashing ESPHome replaces the partition table, so restoring the vendor image
requires the full 4 MB backup over serial.

## Tests

```
tests/run.sh
```

No ESPHome or hardware needed — it compiles the pure frame logic with the
host C++ compiler and checks:

- `tests/test_nixie_frame.cpp`: bit-table shape, golden frames, shift-register
  round-trip decode, string parsing, and a full-day invariant (every minute of
  the day lights exactly one digit per tube and only the two colon bits).
- `tests/sim_clock.cpp`: prints boot animation and `HHMMSS` as ASCII tubes,
  raw SPI frame bytes, and the decoded chain output.

## Design notes

- **Brightness**: the `tube_brightness` light owns the LEDC output; the
  display component only shifts frames. `min_power: 40%` keeps the boost
  converter in its linear range (below ~40% physical duty some segments dim).
- **RTC/timezone**: ESPHome's `rx8025t` treats the RTC as UTC (`now()` applies
  the configured timezone). Both `rx8025t` and `sntp` must declare the same
  `timezone`. On the first boot after the vendor firmware (which stored local
  time in the RTC), time may be offset until the first NTP sync rewrites it.
- **Logger UART**: the ESP32-C3 default `USB_SERIAL_JTAG` shares GPIO18/19 with
  this board's brightness PWM and aux output, so the logger is pinned to
  `UART0` (the CH340C USB-C port).
- **No buttons**: this clock has no physical buttons; everything is controlled
  through Home Assistant / the ESPHome API.
- **Night mode**: between `Night Off Time` and `Night On Time` (local time,
  the window may wrap midnight) the display lambda stops refreshing and the
  tubes go blank (all-zero frame, as in the vendor firmware's auto on/off),
  and RGB LEDs are switched off; their previous colour/brightness is restored
  when the window ends. All three controls are HA entities and persist across
  reboots. An `interval` re-checks the window every 20 s and at boot.
- **Diagnostic probe**: `i2c_probe` runs once at boot and publishes what it
  finds on the I²C bus (disable it in `inixie-clock.yaml` if you don't need it).

## License

MIT — see [LICENSE](LICENSE).
