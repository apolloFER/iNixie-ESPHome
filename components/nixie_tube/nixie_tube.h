#pragma once

#include <cstdint>
#include <string>
#include <utility>

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/time.h"
#include "esphome/components/display/display.h"
#include "esphome/components/spi/spi.h"
#include "nixie_frame.h"

namespace esphome::nixie_tube {

class NixieTubeDisplay;

using nixie_tube_writer_t = display::DisplayWriter<NixieTubeDisplay>;

/// 6-digit nixie display driven through a 64-bit shift register chain.
class NixieTubeDisplay final
    : public PollingComponent,
      public spi::SPIDevice<spi::BIT_ORDER_MSB_FIRST, spi::CLOCK_POLARITY_LOW,
                            spi::CLOCK_PHASE_LEADING, spi::DATA_RATE_5MHZ> {
 public:
  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override;

  void set_latch_pin(GPIOPin *pin) { this->latch_pin_ = pin; }
  void set_writer(nixie_tube_writer_t &&writer) { this->writer_ = std::move(writer); }

  // API callable from YAML lambdas (`it.`):
  // prints up to 6 chars; digits 0-9, anything else blanks that tube;
  // a ':' anywhere in the string lights the colon.
  uint8_t print(const char *str);
  uint8_t print(const std::string &str) { return this->print(str.c_str()); }
  uint8_t printf(const char *format, ...) __attribute__((format(printf, 2, 3)));
  uint8_t strftime(const char *format, ESPTime time) __attribute__((format(strftime, 2, 0)));

  /// Turn the colon anodes on/off without changing the displayed digits.
  void set_colon(bool on);

 protected:
  void show_digits_(const char *six, bool colon);
  void show_frame_(const uint8_t frame[8]);

  GPIOPin *latch_pin_{nullptr};
  nixie_tube_writer_t writer_{};

  bool colon_{false};
  char current_[7]{"------"};
};

}  // namespace esphome::nixie_tube
