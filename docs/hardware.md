# Hardware reference — 6-tube iNixie clock

Findings from reverse-engineering the vendor firmwares and confirming on the
physical board.

## MCU and flash

- **ESP32-C3-MINI** (ESP32-C3 rev v0.4, single core, 160 MHz), 4 MB flash
  (DIO, 80 MHz), board variant `esp32-c3-m1i-kit`
- **CH340C** USB-C serial on UART0, 115200 baud

## Pin and bus map

| Function | Interface | Pin / address | Notes |
|---|---|---|---|
| Nixie tube shift registers | SPI mode 0, MSB-first | SCK GPIO9, MOSI GPIO7 | 8 × TM74HC595 chain (64 bits), 8 bytes/frame |
| Shift register latch | GPIO output | GPIO10 | low → 8-byte transfer → high |
| Tube brightness | LEDC PWM 8-bit | GPIO18 | **use ≥ 20 kHz**; vendor 300 Hz causes coil whine |
| RGB LEDs, 6 × WS2812 | RMT | GPIO1 | one LED under each tube socket, GRB order |
| LDR light sensor | ADC1 | GPIO0 | auto-brightness |
| RTC RX8025T | I²C 0x32 | SDA GPIO8, SCL GPIO2 | 7-byte BCD time at reg 0x00 |
| Accelerometer LIS3DH | I²C 0x19 | SDA GPIO8, SCL GPIO2 | WHO_AM_I = 0x33 |
| Aux / status output | GPIO output | GPIO19 | driven low |
| Serial console | UART0 | default | 115200 |

Not populated on this clock: AHT20 temp/humidity (I²C 0x38) and physical
buttons (the vendor firmware polls GPIO 3–6, but there is no hardware).

## Nixie display protocol

The 64-bit frame is transmitted over SPI (mode 0, MSB-first), latched by
GPIO10. The bit table maps 6 tubes × 10 digits to 60 of the 64 bits; the
colon anodes are bits **20** and **42** (bits 21 and 43 are unused).

Frame packing: `out[k] = Σ_{b=0..7} bitmap[k*8+b] << b` for k = 0..7.

```
tube | 0  1  2  3  4  5  6  7  8  9
-----+-------------------------------
0    | 60 58 57 55 62 56 59 54 63 61
1    | 52 47 46 44 50 45 53 48 49 51
2    | 38 36 35 33 40 34 37 32 41 39
3    | 28 26 25 23 30 24 27 22 31 29
4    | 18 10 11 13 16 12 19 14 15 17
5    |  6  4  3  1  8  2  7  0  9  5
```

Tube 0 is the leftmost socket. `components/nixie_tube/nixie_frame.h` holds
this table; `tests/` verifies it against golden frames and a simulated
shift-register chain.

## Brightness behaviour

- LEDC on GPIO18, **inverted**: brightness 1.0 → duty 0 (full), 0.0 → duty 1.0.
- Below ~40% physical duty the ~170 V boost converter sags and parts of digits
  go dark. The config therefore floors the output with `min_power: 50%`.
- 20 kHz PWM is inaudible; the vendor's 300 Hz setting produces the coil whine.

## Power / safety

- Two TPS55340 boost stages (5 V → ~170 V) drive the tubes. Never probe the
  high-voltage side.
- Remove the nixie tubes for the first flash to keep the HV rail unloaded.

## Boot / serial behaviour

- No BOOT button: esptool resets via the CH340C DTR/RTS lines (`DTR` = IO9
  strap, `RTS` = EN). Opening the serial port with default pyserial settings
  asserts both and holds the chip in download mode — the log script opens with
  both deasserted and pulses EN.
- The CH340 link is reliable at 115200 baud; 460800 can corrupt reads.
- Flash layout: bootloader at `0x0`, partition table at `0x8000`, app at
  `0x10000`. ESPHome generates its own partition table, so restoring the
  vendor image requires the full 4 MB backup.
