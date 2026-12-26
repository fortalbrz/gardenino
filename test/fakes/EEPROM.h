// Mirrors the ESP8266 EEPROM library: RAM buffer over flash. Without begin() reads return 0
// and writes are ignored; without commit() nothing reaches the flash.
#pragma once

#include <vector>

#include "Arduino.h"

namespace sim {
inline std::vector<uint8_t> flash(4096, 0xFF);  // erased flash
inline int flashCommits = 0;
}  // namespace sim

class FakeEEPROM {
 public:
  void begin(size_t size) {
    data_.assign(sim::flash.begin(), sim::flash.begin() + size);
    dirty_ = false;
  }
  uint8_t read(int address) {
    return static_cast<size_t>(address) < data_.size() ? data_[address] : 0;
  }
  void write(int address, uint8_t value) {
    if (static_cast<size_t>(address) >= data_.size() || data_[address] == value) return;
    data_[address] = value;
    dirty_ = true;
  }
  bool commit() {
    if (data_.empty()) return false;
    if (!dirty_) return true;
    std::copy(data_.begin(), data_.end(), sim::flash.begin());
    dirty_ = false;
    sim::flashCommits++;
    return true;
  }
  void powerOff() { data_.clear(); }

 private:
  std::vector<uint8_t> data_;
  bool dirty_ = false;
};
inline FakeEEPROM EEPROM;
