// Pure frame logic for the 6-tube x 64-bit nixie shift register chain.
// No ESPHome headers here so it also builds on the host for unit tests
// (see tests/).
#pragma once

#include <cstdint>
#include <cstring>

namespace esphome::nixie_tube {

// 6 tubes x 10 digits -> bit index in the 64-bit shift register frame.
// Verified against both vendor firmware images.
static constexpr uint8_t NIXIE_TUBE_BIT_TABLE[6][10] = {
    {60, 58, 57, 55, 62, 56, 59, 54, 63, 61}, // tube 0
    {52, 47, 46, 44, 50, 45, 53, 48, 49, 51}, // tube 1
    {38, 36, 35, 33, 40, 34, 37, 32, 41, 39}, // tube 2
    {28, 26, 25, 23, 30, 24, 27, 22, 31, 29}, // tube 3
    {18, 10, 11, 13, 16, 12, 19, 14, 15, 17}, // tube 4
    { 6,  4,  3,  1,  8,  2,  7,  0,  9,  5}, // tube 5
};

// Bit 21 and bit 43 are unused; the colon anodes are bits 20 and 42.
static constexpr uint8_t NIXIE_COLON_BIT_A = 20;
static constexpr uint8_t NIXIE_COLON_BIT_B = 42;

// Parse a user string into 6 tube slots.
// - ':' anywhere lights the colon and is not placed in a slot.
// - up to 6 remaining chars fill slots 0..5; extra chars are ignored.
// - unfilled slots become '-' (blank); non-digit chars stay as-is and blank in build_bitmap.
inline void parse_digits(const char *str, char six[6], bool *colon) {
  for (int i = 0; i < 6; i++)
    six[i] = '-';
  bool c = false;
  int pos = 0;
  if (str != nullptr) {
    for (const char *p = str; *p != '\0'; p++) {
      if (*p == ':') {
        c = true;
      } else if (pos < 6) {
        six[pos++] = *p;
      }
    }
  }
  *colon = c;
}

// Set the 64 bitmap bits for the 6 tube slots and colon.
inline void build_bitmap(const char *six, bool colon, uint8_t bitmap[64]) {
  std::memset(bitmap, 0, 64);
  for (int tube = 0; tube < 6; tube++) {
    char c = six[tube];
    if (c >= '0' && c <= '9')
      bitmap[NIXIE_TUBE_BIT_TABLE[tube][c - '0']] = 1;
  }
  if (colon) {
    bitmap[NIXIE_COLON_BIT_A] = 1;
    bitmap[NIXIE_COLON_BIT_B] = 1;
  }
}

// Pack bitmap[64] -> 8 frame bytes, identical to the vendor firmware:
//   out[k] = sum_{b=0..7} bitmap[k*8+b] << b
inline void pack_frame(const uint8_t bitmap[64], uint8_t frame[8]) {
  for (int k = 0; k < 8; k++) {
    uint8_t v = 0;
    for (int b = 0; b < 8; b++) {
      if (bitmap[k * 8 + b])
        v |= static_cast<uint8_t>(1u << b);
    }
    frame[k] = v;
  }
}

// Convenience: string -> frame bytes. Returns colon state.
inline bool make_frame(const char *str, uint8_t frame[8]) {
  char six[6];
  bool colon;
  parse_digits(str, six, &colon);
  uint8_t bitmap[64];
  build_bitmap(six, colon, bitmap);
  pack_frame(bitmap, frame);
  return colon;
}

}  // namespace esphome::nixie_tube
