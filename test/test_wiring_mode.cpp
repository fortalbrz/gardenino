// WIRING_TEST_MODE: interactive bench test on the serial monitor, no network involved.
#define WIRING_TEST_MODE true
#include "harness.h"

// each loop() shows the menu and serves one option, waiting for the input as long as it takes
static void type(const std::string& text) { Serial.input.insert(Serial.input.end(), text.begin(), text.end()); }

TEST(WiringMode, ShowsTheMenuWithoutWiFi) {
  sim::wifiUp = false;
  boot();
  type("9\n");
  loop();
  EXPECT_NE(Serial.output.find("Select one option"), std::string::npos);
  EXPECT_NE(Serial.output.find("Invalid option"), std::string::npos);
}

TEST(WiringMode, PulsesEveryRelayTwiceEvenWithWetSoil) {
  sim::analogValue = 0;
  boot();
  type("2\n");
  loop();
  for (uint8_t pin : RELAY_PIN_MAP) {
    EXPECT_EQ(sim::lowTransitions[pin], 2) << "pin " << int(pin);
    EXPECT_FALSE(sim::relayOn(pin)) << "pin " << int(pin);
  }
}

TEST(WiringMode, PrintsTheMoistureReading) {
  sim::analogValue = 84;
  boot();
  type("1\n");
  sim::deadline = sim::elapsed + 5 * SECOND;
  EXPECT_THROW(loop(), sim::Blocked);  // keeps printing until a key is sent
  EXPECT_NE(Serial.output.find("Soil moisture: 91% [84]"), std::string::npos);
  sim::deadline = UINT64_MAX;
}
