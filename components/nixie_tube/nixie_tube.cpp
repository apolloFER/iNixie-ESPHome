#include "nixie_tube.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::nixie_tube {

ESPHOME_LOG_TAG(TAG, "display.nixie_tube");

void NixieTubeDisplay::setup() {
  this->spi_setup();
  setup_output_pin(this->latch_pin_, false);
  std::memcpy(this->current_, "------", 6);
  this->current_[6] = '\0';
  this->show_digits_(this->current_, false);
}

float NixieTubeDisplay::get_setup_priority() const { return setup_priority::PROCESSOR; }

void NixieTubeDisplay::dump_config() {
  ESP_LOGCONFIG(TAG, "Nixie Tube Display:");
  LOG_PIN("  Latch Pin: ", this->latch_pin_);
  LOG_UPDATE_INTERVAL(this);
}

void NixieTubeDisplay::update() {
  if (this->writer_.has_value())
    (*this->writer_)(*this);
}

void NixieTubeDisplay::set_colon(bool on) {
  if (this->colon_ == on)
    return;
  this->show_digits_(this->current_, on);
}

uint8_t NixieTubeDisplay::print(const char *str) {
  char six[6];
  bool colon;
  parse_digits(str, six, &colon);
  this->show_digits_(six, colon);
  return 6;
}

uint8_t NixieTubeDisplay::printf(const char *format, ...) {
  char buf[32];
  va_list args;
  va_start(args, format);
  vsnprintf(buf, sizeof(buf), format, args);
  va_end(args);
  return this->print(buf);
}

uint8_t NixieTubeDisplay::strftime(const char *format, ESPTime time) {
  char buf[32];
  size_t len = time.strftime(buf, sizeof(buf), format);
  if (len == 0)
    return 0;
  return this->print(buf);
}

void NixieTubeDisplay::show_digits_(const char *six, bool colon) {
  this->colon_ = colon;
  std::memcpy(this->current_, six, 6);
  this->current_[6] = '\0';

  uint8_t bitmap[64];
  build_bitmap(six, colon, bitmap);

  uint8_t frame[8];
  pack_frame(bitmap, frame);
  this->show_frame_(frame);
}

void NixieTubeDisplay::show_frame_(const uint8_t frame[8]) {
  // Latch low -> shift out 8 bytes -> latch high (mode 0, MSB-first).
  this->latch_pin_->digital_write(false);
  this->enable();
  this->write_array(frame, 8);
  this->disable();
  this->latch_pin_->digital_write(true);
}

}  // namespace esphome::nixie_tube
