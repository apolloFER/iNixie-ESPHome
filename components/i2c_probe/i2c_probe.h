#pragma once

#include <string>

#include "esphome/core/component.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::i2c_probe {

class I2CProbeComponent final : public Component {
 public:
  void setup() override;
  void dump_config() override;

  void set_i2c_bus(i2c::I2CBus *bus) { this->bus_ = bus; }
  void set_report_sensor(text_sensor::TextSensor *sensor) { this->report_ = sensor; }
  void set_scan_on_boot(bool scan) { this->scan_on_boot_ = scan; }

  /// Scan the bus and probe known devices. Returns the single-line report.
  std::string run_scan();

 protected:
  bool read_reg_(uint8_t addr, uint8_t reg, uint8_t *data, size_t len);

  i2c::I2CBus *bus_{nullptr};
  text_sensor::TextSensor *report_{nullptr};
  bool scan_on_boot_{true};
};

}  // namespace esphome::i2c_probe
