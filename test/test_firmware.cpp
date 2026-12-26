// Default configuration (moisture sensor and watering watchdog compiled in).
#include "harness.h"

const uint8_t VALVE = D1;

// ---- boot ----------------------------------------------------------------------------------

TEST(Boot, NeverEnergizesARelay) {
  boot();
  for (uint8_t pin : RELAY_PIN_MAP) {
    EXPECT_TRUE(sim::isOutput[pin]) << "pin " << int(pin);
    EXPECT_EQ(sim::lowTransitions[pin], 0) << "pin " << int(pin);
  }
}

TEST(Boot, DoesNotWaitForWiFi) {
  sim::wifiUp = false;
  boot();
  runFor(MINUTE);
}

TEST(Boot, RetriesWiFiUntilTheAccessPointIsBack) {
  sim::wifiUp = false;
  boot();
  runFor(10 * MINUTE);
  EXPECT_GT(sim::wifiBeginCalls, 1);
  EXPECT_LE(sim::wifiBeginCalls, 15);  // each begin() restarts the association: do not hammer it
  sim::wifiUp = true;
  runFor(10 * SECOND);
  EXPECT_TRUE(sim::broker.session);
}

// ---- watering watchdog -----------------------------------------------------------------------

TEST(Watchdog, ClosesTheValveAfterFiveMinutes) {
  bootOnline();
  command("watering");
  EXPECT_TRUE(sim::relayOn(VALVE));
  runFor(4 * MINUTE);
  EXPECT_TRUE(sim::relayOn(VALVE));
  runFor(MINUTE);
  EXPECT_FALSE(sim::relayOn(VALVE));
  EXPECT_TRUE(stateHas("\"relay_1\": \"off\""));
}

TEST(Watchdog, ClosesTheValveWhileTheBrokerIsDown) {
  bootOnline();
  command("watering");
  sim::broker.up = false;
  runFor(5 * MINUTE + 15 * SECOND);
  EXPECT_FALSE(sim::relayOn(VALVE));
}

TEST(Watchdog, ClosesTheValveWhileWiFiIsDown) {
  bootOnline();
  command("watering");
  sim::wifiUp = false;
  runFor(5 * MINUTE + 15 * SECOND);
  EXPECT_FALSE(sim::relayOn(VALVE));
}

TEST(Watchdog, SurvivesTheMillisRollover) {
  sim::now = UINT32_MAX - MINUTE;
  bootOnline();
  command("watering");
  runFor(4 * MINUTE);
  EXPECT_TRUE(sim::relayOn(VALVE));
  runFor(MINUTE + 5 * SECOND);
  EXPECT_FALSE(sim::relayOn(VALVE));
}

TEST(Watchdog, RepeatedOnCommandsDoNotExtendTheLimit) {
  bootOnline();
  command("relay 1 on");
  runFor(4 * MINUTE);
  command("relay 1 on");
  runFor(MINUTE);
  EXPECT_FALSE(sim::relayOn(VALVE));
}

TEST(Watchdog, CanBeDisabled) {
  bootOnline();
  command("watchdog off");
  command("watering");
  runFor(20 * MINUTE);
  EXPECT_TRUE(sim::relayOn(VALVE));
  EXPECT_TRUE(stateHas("\"watchdog\": \"off\""));
}

TEST(Watchdog, OnlyLimitsTheValve) {
  bootOnline();
  command("light on");
  runFor(20 * MINUTE);
  EXPECT_TRUE(sim::relayOn(D2));
}

// ---- MQTT session ----------------------------------------------------------------------------

TEST(Mqtt, ReconnectsAndReportsTheStateChangedWhileOffline) {
  bootOnline();
  command("watering");
  sim::broker.up = false;
  sim::broker.dropDevice();
  runFor(6 * MINUTE);
  sim::broker.up = true;
  runFor(15 * SECOND);
  EXPECT_TRUE(sim::broker.session);
  EXPECT_TRUE(stateHas("\"relay_1\": \"off\""));
}

TEST(Mqtt, DoesNotReplayARetainedCommandOnReconnect) {
  bootOnline();
  sim::broker.publish("gardenino/cmd", "relay 1 on", true);
  runFor(6 * MINUTE);
  ASSERT_FALSE(sim::relayOn(VALVE));  // closed by the watchdog
  sim::broker.dropDevice();
  runFor(15 * SECOND);
  ASSERT_TRUE(sim::broker.session);
  EXPECT_FALSE(sim::relayOn(VALVE));
  EXPECT_EQ(sim::broker.retained.count("gardenino/cmd"), 0u);
}

TEST(Mqtt, RetainsOnlineAndLeavesAnOfflineWill) {
  bootOnline();
  EXPECT_EQ(sim::broker.retained["gardenino/available"], "online");
  sim::broker.dropDevice();
  EXPECT_EQ(sim::broker.retained["gardenino/available"], "offline");
}

TEST(Mqtt, HandlesABurstOfCommandsWithinASecond) {
  bootOnline();
  for (const char* payload : {"relay 2 on", "relay 3 on", "relay 4 on", "relay 5 on", "relay 6 on"})
    sim::broker.publish("gardenino/cmd", payload);
  runFor(SECOND);
  for (uint8_t pin : {D2, D5, D6, D7, D3}) EXPECT_TRUE(sim::relayOn(pin)) << "pin " << int(pin);
}

TEST(Mqtt, PublishesOneStateForAllRelays) {
  bootOnline();
  size_t before = sim::broker.payloadsOn("gardenino/state").size();
  command("relays on");
  EXPECT_EQ(sim::broker.payloadsOn("gardenino/state").size(), before + 1);
}

TEST(Mqtt, PublishesTheDocumentedStateFormat) {
  bootOnline();
  sim::analogValue = 84;
  command("refresh");
  command("sensor off");
  command("light on");
  EXPECT_EQ(lastState(),
            "{\"relay_1\": \"off\", \"relay_2\": \"on\", \"relay_3\": \"off\", \"relay_4\": \"off\", "
            "\"relay_5\": \"off\", \"relay_6\": \"off\", \"relay_7\": \"off\", \"relay_8\": \"off\", "
            "\"sensor\": \"off\", \"watchdog\": \"on\", \"moisture\": 91, \"cond\": 84, \"soil\": \"wet\"}");
}

TEST(Mqtt, RefreshesTheStatePeriodically) {
  bootOnline();
  size_t before = sim::broker.payloadsOn("gardenino/state").size();
  runFor(10 * MINUTE);
  size_t updates = sim::broker.payloadsOn("gardenino/state").size() - before;
  EXPECT_GE(updates, 4u);
  EXPECT_LE(updates, 5u);
}

// ---- commands --------------------------------------------------------------------------------

struct RelayCommandCase {
  const char* on;
  const char* off;
  uint8_t pin;
};

static void PrintTo(const RelayCommandCase& command, std::ostream* out) { *out << command.on; }

class RelayCommands : public testing::TestWithParam<RelayCommandCase> {};

TEST_P(RelayCommands, SwitchTheDocumentedPin) {
  bootOnline();
  command(GetParam().on);
  for (uint8_t pin : RELAY_PIN_MAP) EXPECT_EQ(sim::relayOn(pin), pin == GetParam().pin) << "pin " << int(pin);
  command(GetParam().off);
  EXPECT_FALSE(sim::relayOn(GetParam().pin));
}

INSTANTIATE_TEST_SUITE_P(All, RelayCommands,
                         testing::Values(RelayCommandCase{"relay 1 on", "relay 1 off", D1},
                                         RelayCommandCase{"watering", "relay 1 off", D1},
                                         RelayCommandCase{"relay 2 on", "relay 2 off", D2},
                                         RelayCommandCase{"light on", "light off", D2},
                                         RelayCommandCase{"relay 3 on", "relay 3 off", D5},
                                         RelayCommandCase{"light flood 1 on", "light flood 1 off", D5},
                                         RelayCommandCase{"relay 4 on", "relay 4 off", D6},
                                         RelayCommandCase{"light flood 2 on", "light flood 2 off", D6},
                                         RelayCommandCase{"relay 5 on", "relay 5 off", D7},
                                         RelayCommandCase{"relay 6 on", "relay 6 off", D3},
                                         RelayCommandCase{"relay 7 on", "relay 7 off", D0},
                                         RelayCommandCase{"relay 8 on", "relay 8 off", D4}));

TEST(Commands, RelaysOnAndOffSwitchEverything) {
  bootOnline();
  command("relays on");
  for (uint8_t pin : RELAY_PIN_MAP) EXPECT_TRUE(sim::relayOn(pin)) << "pin " << int(pin);
  command("relays off");
  for (uint8_t pin : RELAY_PIN_MAP) EXPECT_FALSE(sim::relayOn(pin)) << "pin " << int(pin);
}

TEST(Commands, UnknownEmptyAndOversizedPayloadsAreIgnored) {
  bootOnline();
  for (const std::string& payload : {std::string(""), std::string("relay 9 on"), std::string("RELAY 1 ON"),
                                     std::string("relay 1 on "), std::string(200, 'x')})
    command(payload);
  for (uint8_t pin : RELAY_PIN_MAP) EXPECT_FALSE(sim::relayOn(pin)) << "pin " << int(pin);
}

// ---- moisture sensor -------------------------------------------------------------------------

TEST(Moisture, WetSoilBlocksWateringAndReportsTheValveClosed) {
  sim::analogValue = 449;
  bootOnline();
  size_t before = sim::broker.payloadsOn("gardenino/state").size();
  int openings = sim::lowTransitions[VALVE];
  command("watering");
  EXPECT_EQ(sim::lowTransitions[VALVE], openings);
  // Home Assistant needs an answer to flip its switch back
  EXPECT_GT(sim::broker.payloadsOn("gardenino/state").size(), before);
  EXPECT_TRUE(stateHas("\"relay_1\": \"off\""));
}

TEST(Moisture, DisabledSensorAllowsWateringWetSoil) {
  sim::analogValue = 100;
  bootOnline();
  command("sensor off");
  command("watering");
  EXPECT_TRUE(sim::relayOn(VALVE));
}

TEST(Moisture, FirstStateAfterBootHasARealReading) {
  sim::analogValue = 600;
  bootOnline();
  EXPECT_TRUE(stateHas("\"moisture\": 41, \"cond\": 600, \"soil\": \"ok\""));
}

TEST(Moisture, RefreshReadsTheSensorImmediately) {
  bootOnline();
  sim::analogValue = 900;
  command("refresh");
  EXPECT_TRUE(stateHas("\"cond\": 900, \"soil\": \"dry\""));
}

TEST(Moisture, PercentageStaysInRange) {
  bootOnline();
  sim::analogValue = 1024;
  command("refresh");
  EXPECT_TRUE(stateHas("\"moisture\": 0,"));
  sim::analogValue = 0;
  command("refresh");
  EXPECT_TRUE(stateHas("\"moisture\": 100,"));
}

// ---- persisted options -----------------------------------------------------------------------

static void reboot() {
  EEPROM.powerOff();
  sim::broker.dropDevice();
  bootOnline();
}

TEST(Config, OptionsSurviveAReboot) {
  bootOnline();
  command("watchdog off");
  command("sensor off");
  reboot();
  EXPECT_TRUE(stateHas("\"sensor\": \"off\", \"watchdog\": \"off\""));
}

TEST(Config, UnrecognizedFlashContentFallsBackToTheSafeDefaults) {
  for (uint8_t content : {0xFF, 0x00, 0x01}) {
    sim::flash[0] = content;
    reboot();
    EXPECT_TRUE(stateHas("\"sensor\": \"on\", \"watchdog\": \"on\"")) << "flash " << int(content);
  }
}

TEST(Config, RepeatedCommandsDoNotWearTheFlash) {
  bootOnline();
  command("watchdog off");
  int commits = sim::flashCommits;
  for (int i = 0; i < 5; i++) command("watchdog off");
  EXPECT_EQ(sim::flashCommits, commits);
}
