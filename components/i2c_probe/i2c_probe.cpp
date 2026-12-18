#include "i2c_probe.h"

#include <cstdio>
#include <sstream>
#include <vector>

#include "esphome/core/log.h"

namespace esphome::i2c_probe {

ESPHOME_LOG_TAG(TAG, "i2c_probe");

void I2CProbeComponent::setup() {
  if (this->bus_ == nullptr) {
    ESP_LOGE(TAG, "I2C bus is not set");
    return;
  }
  if (this->scan_on_boot_) {
    std::string report = this->run_scan();
    if (this->report_ != nullptr)
      this->report_->publish_state(report);
  }
}

void I2CProbeComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "I2C Probe:");
  ESP_LOGCONFIG(TAG, "  Scan on boot: %s", YESNO(this->scan_on_boot_));
}

bool I2CProbeComponent::read_reg_(uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
  return this->bus_->write_readv(addr, &reg, 1, data, len) == i2c::ERROR_OK;
}

std::string I2CProbeComponent::run_scan() {
  std::ostringstream out;
  std::vector<uint8_t> found;

  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    auto err = this->bus_->write_readv(addr, nullptr, 0, nullptr, 0);
    if (err == i2c::ERROR_OK) {
      found.push_back(addr);
      ESP_LOGI(TAG, "Found device at 0x%02X", addr);
      out << "0x" << std::hex << (int) addr << std::dec << " ";
    }
  }
  if (found.empty()) {
    ESP_LOGW(TAG, "No I2C devices found");
    out << "none";
    return out.str();
  }

  for (uint8_t addr : found) {
    uint8_t buf[8];
    if (addr == 0x19) {
      // LIS3DH: WHO_AM_I at 0x0F == 0x33
      if (this->read_reg_(0x19, 0x0F, buf, 1)) {
        ESP_LOGI(TAG, "0x19 WHO_AM_I = 0x%02X%s", buf[0], buf[0] == 0x33 ? " (LIS3DH)" : "");
        out << " | 0x19=0x" << std::hex << (int) buf[0] << std::dec;
      }
      if (this->read_reg_(0x19, 0x20, buf, 8)) {
        out << " ctrl:";
        for (int i = 0; i < 8; i++) {
          char tmp[8];
          snprintf(tmp, sizeof(tmp), "%02X", buf[i]);
          out << tmp;
        }
      }
    } else if (addr == 0x38) {
      // AHT20: status byte
      if (this->read_reg_(0x38, 0x00, buf, 1)) {
        ESP_LOGI(TAG, "0x38 AHT20 status = 0x%02X", buf[0]);
        out << " | 0x38=0x" << std::hex << (int) buf[0] << std::dec;
      }
    } else if (addr == 0x32) {
      // RX8025T: first 7 BCD time bytes
      if (this->read_reg_(0x32, 0x00, buf, 7)) {
        ESP_LOGI(TAG, "0x32 RX8025T: %02X %02X %02X %02X %02X %02X %02X", buf[0], buf[1], buf[2],
                 buf[3], buf[4], buf[5], buf[6]);
        out << " | 0x32=ok";
      }
    } else {
      // generic: dump the first bytes from register 0
      if (this->read_reg_(addr, 0x00, buf, 8)) {
        ESP_LOGI(TAG, "0x%02X reg0: %02X %02X %02X %02X %02X %02X %02X %02X", addr, buf[0], buf[1],
                 buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]);
        char tmp[48];
        snprintf(tmp, sizeof(tmp), " | 0x%02X=0x%02X%02X%02X%02X", addr, buf[0], buf[1], buf[2],
                 buf[3]);
        out << tmp;
      }
    }
  }
  ESP_LOGI(TAG, "Scan report: %s", out.str().c_str());
  return out.str();
}

}  // namespace esphome::i2c_probe
