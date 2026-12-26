// Drives the sketch through setup()/loop(), exactly as the Arduino core does.
#pragma once

#include <gtest/gtest.h>

// the sketch has no credentials: these ones are only for the simulated network
#define WIFI_SSID "test network"
#define WIFI_PASSWORD "test wifi password"
#define MQTT_USERNAME "test user"
#define MQTT_PASSWORD "test mqtt password"

#include "../gardenino/gardenino.ino"

const uint32_t SECOND = 1000;
const uint32_t MINUTE = 60 * SECOND;
const uint8_t RELAY_PIN_MAP[] = {D1, D2, D5, D6, D7, D3, D0, D4};  // documented wiring

// Runs the main loop for the given virtual time. Fails if the firmware stops returning.
inline void runFor(uint32_t ms, uint32_t blockingAllowance = 30 * SECOND) {
  uint64_t end = sim::elapsed + ms;
  sim::deadline = end + blockingAllowance;
  try {
    while (sim::elapsed < end) {
      uint64_t before = sim::elapsed;
      loop();
      if (sim::elapsed == before) sim::advance(1);
    }
  } catch (const sim::Blocked& error) {
    ADD_FAILURE() << error.what();
  }
  sim::deadline = UINT64_MAX;
}

inline void boot() {
  sim::deadline = sim::elapsed + 10 * SECOND;
  try {
    setup();
  } catch (const sim::Blocked&) {
    ADD_FAILURE() << "setup() blocked";
  }
  sim::deadline = UINT64_MAX;
}

inline void bootOnline() {
  boot();
  runFor(5 * SECOND);
  ASSERT_TRUE(sim::broker.session);
}

inline void command(const std::string& payload) {
  sim::broker.publish("gardenino/cmd", payload);
  runFor(3 * SECOND);
}

inline std::string lastState() {
  auto states = sim::broker.payloadsOn("gardenino/state");
  return states.empty() ? "" : states.back();
}

inline bool stateHas(const std::string& fragment) { return lastState().find(fragment) != std::string::npos; }
