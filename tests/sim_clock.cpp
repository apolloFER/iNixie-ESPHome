// Host-side simulator for the clock's display logic.
// Mirrors the inixie-clock.yaml display lambda: boot animation (0..2500 ms), then HHMMSS
// with a 1 Hz blinking colon. Prints ASCII tubes and the raw SPI frame bytes,
// and decodes the frame through a simulated 8x74HC595 chain to prove the
// transmit path matches what the tubes would show.
//
// Usage: sim_clock [HH [MM [SS [elapsed_ms]]]]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../components/nixie_tube/nixie_frame.h"

using namespace esphome::nixie_tube;

// Same timing as inixie-clock.yaml: 5*300 ms steps + 1000 ms hold.
static void boot_string(uint32_t elapsed, char six[7]) {
  int lit = (elapsed < 1500) ? (int) (elapsed / 300 + 1) : 6;
  if (lit > 6)
    lit = 6;
  for (int i = 0; i < 6; i++)
    six[i] = (i < lit) ? '8' : '-';
  six[6] = '\0';
}

static std::string decode_chain(const uint8_t frame[8]) {
  uint64_t reg = 0;
  for (int k = 0; k < 8; k++) {
    for (int bit = 7; bit >= 0; bit--)
      reg = (reg << 1) | ((frame[k] >> bit) & 1u);
  }
  auto q = [&](int p) { return (reg >> p) & 1u; };
  std::string out;
  for (int tube = 0; tube < 6; tube++) {
    for (int d = 0; d < 10; d++) {
      int i = NIXIE_TUBE_BIT_TABLE[tube][d];
      int p = (7 - i / 8) * 8 + (i % 8);
      if (q(p)) {
        out += char('0' + d);
        break;
      }
    }
    if ((int) out.size() != tube + 1)
      out += '-';
  }
  auto qb = [&](int i) {
    int p = (7 - i / 8) * 8 + (i % 8);
    return q(p);
  };
  if (qb(NIXIE_COLON_BIT_A) && qb(NIXIE_COLON_BIT_B))
    out += " :";
  return out;
}

static void render(const char *label, const char *six, bool colon) {
  uint8_t frame[8];
  make_frame(six, frame);
  if (colon) {
    uint8_t bm[64];
    build_bitmap(six, true, bm);
    pack_frame(bm, frame);
  }
  char ascii[32];
  std::snprintf(ascii, sizeof(ascii), "%c%c%c%c%c%c%s", six[0], six[1], six[2], six[3], six[4],
                six[5], colon ? " :" : "");
  std::printf("%-14s tubes=[%s] frame=", label, ascii);
  for (int i = 0; i < 8; i++)
    std::printf("%02X%s", frame[i], i == 7 ? "" : " ");
  std::printf(" decoded=[%s]\n", decode_chain(frame).c_str());
}

int main(int argc, char **argv) {
  int hh = argc > 1 ? std::atoi(argv[1]) : 12;
  int mm = argc > 2 ? std::atoi(argv[2]) : 34;
  int ss = argc > 3 ? std::atoi(argv[3]) : 56;
  uint32_t elapsed = argc > 4 ? (uint32_t) std::atoi(argv[4]) : 10000;

  if (elapsed < 2500) {
    // Boot animation sampled every 250 ms (display update_interval).
    std::printf("boot animation (0..2500 ms):\n");
    for (uint32_t t = 0; t < 2500; t += 300) {
      char six[7];
      boot_string(t, six);
      render("boot", six, false);
    }
    char six[7];
    boot_string(2500, six);
    render("boot-done", six, false);
    return 0;
  }

  char six[7];
  std::snprintf(six, sizeof(six), "%02d%02d%02d", hh, mm, ss);
  bool blink = (ss % 2) == 0;
  render("clock", six, blink);
  return 0;
}
