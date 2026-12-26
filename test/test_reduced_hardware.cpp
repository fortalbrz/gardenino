// No moisture sensor, and D4 used as a heartbeat LED instead of relay #8.
#define USE_MOISTURE_SENSOR false
#define USE_BUILTIN_BLINKING_LED true
#include "harness.h"

TEST(ReducedHardware, WatersWithoutASensorAndKeepsTheWatchdog) {
  sim::analogValue = 0;  // floating input: would read as "wet"
  bootOnline();
  command("watering");
  EXPECT_TRUE(sim::relayOn(D1));
  runFor(5 * MINUTE);
  EXPECT_FALSE(sim::relayOn(D1));
}

TEST(ReducedHardware, BlinksTheLedOncePerSecond) {
  bootOnline();
  int before = sim::lowTransitions[D4];
  runFor(20 * SECOND);
  EXPECT_NEAR(sim::lowTransitions[D4] - before, 10, 1);
}

TEST(ReducedHardware, IgnoresRelayEight) {
  bootOnline();
  command("relay 8 on");
  EXPECT_TRUE(stateHas("\"relay_8\": \"off\""));
}
