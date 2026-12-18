// Host unit tests for the pure nixie frame logic (nixie_frame.h).
// Build/run: tests/run.sh
#include <cstdio>
#include <cstring>
#include <string>

#include "../components/nixie_tube/nixie_frame.h"

using namespace esphome::nixie_tube;

static int g_failures = 0;

static void fail(const char *file, int line, const std::string &msg) {
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, msg.c_str());
  g_failures++;
}

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) fail(__FILE__, __LINE__, "expected: " #cond);           \
  } while (0)

#define CHECK_EQ_HEX(actual, expected)                                    \
  do {                                                                    \
    unsigned _a = (unsigned) (actual), _e = (unsigned) (expected);        \
    if (_a != _e) {                                                       \
      char _buf[64];                                                      \
      std::snprintf(_buf, sizeof(_buf), "%s: got 0x%02X expected 0x%02X", \
                    #actual, _a, _e);                                     \
      fail(__FILE__, __LINE__, _buf);                                     \
    }                                                                     \
  } while (0)

static std::string hex_frame(const uint8_t frame[8]) {
  char buf[32];
  int n = 0;
  for (int i = 0; i < 8; i++)
    n += std::snprintf(buf + n, sizeof(buf) - n, i ? " %02X" : "%02X", frame[i]);
  return buf;
}

static void check_frame(const char *str, const uint8_t expected[8]) {
  uint8_t frame[8] = {0};
  make_frame(str, frame);
  if (std::memcmp(frame, expected, 8) != 0) {
    fail(__FILE__, __LINE__,
         std::string("frame for '") + str + "': got [" + hex_frame(frame) + "] expected [" +
             hex_frame(expected) + "]");
  }
}

// Golden frame bytes for known inputs (bit table + packing).
// (out[k] = sum bitmap[k*8+b] << b; colon bits 20 and 42.)
static void test_golden_frames() {
  const uint8_t all_zero[8] = {0x40, 0x00, 0x04, 0x10, 0x40, 0x00, 0x10, 0x10};
  const uint8_t one_to_six[8] = {0x80, 0x10, 0x00, 0x40, 0x02, 0x40, 0x00, 0x04};
  const uint8_t one_to_six_colon[8] = {0x80, 0x10, 0x10, 0x40, 0x02, 0x44, 0x00, 0x04};
  const uint8_t all_eight[8] = {0x00, 0x82, 0x00, 0x80, 0x00, 0x02, 0x02, 0x80};
  const uint8_t blank[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  const uint8_t boot1[8] = {0, 0, 0, 0, 0, 0, 0, 0x80};
  const uint8_t boot5[8] = {0x00, 0x80, 0x00, 0x80, 0x00, 0x02, 0x02, 0x80};
  const uint8_t nine[8] = {0, 0, 0, 0, 0, 0, 0, 0x20};

  check_frame("000000", all_zero);
  check_frame("123456", one_to_six);
  check_frame("123456:", one_to_six_colon);
  check_frame("888888", all_eight);
  check_frame("------", blank);
  check_frame("8-----", boot1);
  check_frame("88888-", boot5);
  check_frame("9", nine);
  // ':' anywhere is stripped, not placed in a slot.
  check_frame("12:34:56", one_to_six_colon);
  // Non-digit chars blank their tube slot (tube 2 = '-').
  const uint8_t blank_tube2[8] = {0x80, 0x10, 0x00, 0x40, 0x00, 0x40, 0x00, 0x04};
  check_frame("12-456", blank_tube2);
}

// Feeding the 8 bytes into 8 cascaded 74HC595s (MSB-first per byte) must
// reproduce exactly the intended one-hot digits and colon bits.
static void test_shift_register_roundtrip() {
  struct Case {
    const char *in;
    const char *digits;
    bool colon;
  } cases[] = {
      {"123456:", "123456", true}, {"000000", "000000", false}, {"888888", "888888", false},
      {"------", "------", false}, {"9", "9-----", false},       {"8-----", "8-----", false},
      {"12:34:56", "123456", true},
  };
  for (const auto &c : cases) {
    uint8_t frame[8];
    make_frame(c.in, frame);

    // Shift in: each byte MSB-first.
    uint64_t reg = 0;
    for (int k = 0; k < 8; k++) {
      for (int bit = 7; bit >= 0; bit--)
        reg = (reg << 1) | ((frame[k] >> bit) & 1u);
    }

    // Output q_p of the chain maps to bitmap index i where
    // p = (7 - i/8)*8 + (i%8).
    auto q = [&](int p) { return (reg >> p) & 1u; };
    std::string decoded;
    for (int tube = 0; tube < 6; tube++) {
      int found = -1;
      for (int d = 0; d < 10; d++) {
        int i = NIXIE_TUBE_BIT_TABLE[tube][d];
        int p = (7 - i / 8) * 8 + (i % 8);
        if (q(p)) {
          if (found != -1)
            fail(__FILE__, __LINE__, std::string("multiple digits lit for input ") + c.in);
          found = d;
        }
      }
      decoded += found >= 0 ? char('0' + found) : '-';
    }
    if (decoded != c.digits)
      fail(__FILE__, __LINE__,
           std::string("decode after shift for '") + c.in + "': got " + decoded + " expected " +
               c.digits);

    auto colon_a = NIXIE_COLON_BIT_A;
    auto colon_b = NIXIE_COLON_BIT_B;
    int pa = (7 - colon_a / 8) * 8 + (colon_a % 8);
    int pb = (7 - colon_b / 8) * 8 + (colon_b % 8);
    if ((bool) q(pa) != c.colon || (bool) q(pb) != c.colon)
      fail(__FILE__, __LINE__, std::string("colon mismatch for ") + c.in);

    // Unused bits 21 and 43 must never be lit by the digits/colon.
    int p21 = (7 - 21 / 8) * 8 + (21 % 8);
    int p43 = (7 - 43 / 8) * 8 + (43 % 8);
    if (q(p21) || q(p43))
      fail(__FILE__, __LINE__, std::string("unused bit lit for ") + c.in);
  }
}

static void test_table_shape() {
  // Every tube/digit maps to a unique bit in 0..63; 60 distinct bits total.
  bool seen[64] = {false};
  for (int t = 0; t < 6; t++) {
    for (int d = 0; d < 10; d++) {
      uint8_t b = NIXIE_TUBE_BIT_TABLE[t][d];
      CHECK(b < 64);
      CHECK(!seen[b]);
      seen[b] = true;
    }
  }
  // Exactly the four gap bits 20, 21, 42, 43 remain unused.
  int unused = 0;
  for (int i = 0; i < 64; i++) {
    if (!seen[i]) {
      unused++;
      CHECK(i == 20 || i == 21 || i == 42 || i == 43);
    }
  }
  CHECK(unused == 4);
}

static void test_parse_digits() {
  char six[6];
  bool colon = false;

  parse_digits(nullptr, six, &colon);
  CHECK(std::memcmp(six, "------", 6) == 0);
  CHECK(!colon);

  parse_digits("", six, &colon);
  CHECK(std::memcmp(six, "------", 6) == 0);
  CHECK(!colon);

  parse_digits("123456789", six, &colon);
  CHECK(std::memcmp(six, "123456", 6) == 0);
  CHECK(!colon);

  parse_digits("12:34:56", six, &colon);
  CHECK(std::memcmp(six, "123456", 6) == 0);
  CHECK(colon);

  parse_digits(":", six, &colon);
  CHECK(std::memcmp(six, "------", 6) == 0);
  CHECK(colon);

  parse_digits("1", six, &colon);
  CHECK(std::memcmp(six, "1-----", 6) == 0);
  CHECK(!colon);
}

// The display lambda uses HHMMSS + blinking colon. Across a full 24 h,
// every frame must light exactly one digit per tube (6 lit bits) or 8 with
// the colon (2 extra bits at 20 and 42), never the gap bits 21/43.
static void test_full_day_invariant() {
  int checked = 0;
  for (int h = 0; h < 24; h++) {
    for (int m = 0; m < 60; m++) {
      for (int s = 0; s < 60; s++) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%02d%02d%02d", h, m, s);
        for (int colon = 0; colon < 2; colon++) {
          char with_colon[9];
          std::snprintf(with_colon, sizeof(with_colon), "%s%s", buf, colon ? ":" : "");
          uint8_t frame[8];
          bool c = make_frame(with_colon, frame);
          CHECK(c == (colon == 1));

          int lit = 0;
          for (int k = 0; k < 8; k++)
            for (int b = 0; b < 8; b++)
              lit += (frame[k] >> b) & 1u;
          CHECK(lit == 6 + (colon ? 2 : 0));

          // Exactly one digit per tube.
          for (int tube = 0; tube < 6; tube++) {
            int digits = 0;
            for (int d = 0; d < 10; d++) {
              int i = NIXIE_TUBE_BIT_TABLE[tube][d];
              digits += (frame[i / 8] >> (i % 8)) & 1u;
            }
            CHECK(digits == 1);
          }
          // Gap bits 21 and 43 are never lit.
          CHECK(((frame[21 / 8] >> (21 % 8)) & 1u) == 0);
          CHECK(((frame[43 / 8] >> (43 % 8)) & 1u) == 0);
          checked++;
        }
      }
    }
  }
  CHECK(checked == 24 * 60 * 60 * 2);
}

int main() {
  test_table_shape();
  test_golden_frames();
  test_shift_register_roundtrip();
  test_parse_digits();
  test_full_day_invariant();
  if (g_failures) {
    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
  }
  std::printf("All nixie frame tests passed.\n");
  return 0;
}
