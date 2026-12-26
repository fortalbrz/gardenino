//---------------------------------------------------------------------------------------------------------------------
//
//   GARDENINO - Garden Wifi with Home Assistant and NodeMCU
//   - Optimized for NodeMCU 1.0 (ESP-12E Module)
//
//   Controls garden watering, lights and other loads through an 8 channel relay module, using
//   [Home Assistant](https://home-assistant.io) over MQTT (e.g. mosquitto broker).
//
//   Features:
//      - 8 relays: watering valve + 7 smart switches (MQTT)
//      - soil moisture sensor: blocks watering when the soil is wet (optional)
//      - watering watchdog: closes the valve after a time limit, even without network (optional)
//      - heartbeat LED instead of relay #8 (optional)
//
//    ------------------         ------------------                ----------
//   |  home assistant  |  <=>  | mosquitto broker |  <=[MQTT]=>  |  NodeMCU |
//    ------------------         ------------------                ----------
//                                   MQTT broker         wifi       gardenino
//
//   Source code, wiring, MQTT protocol and usage examples:
//   - https://github.com/fortalbrz/gardenino
//
//   Libraries (Arduino IDE library manager): PubSubClient 2.8 (Nick O'Leary)
//   Board: "NodeMCU 1.0 (ESP-12E Module)", from the "esp8266" package (ESP8266 Community)
//
//   Execution model:
//   The ESP8266 runs this sketch on a single thread: loop() and the MQTT callback never run at the same
//   time, so the global state needs no locks. The rule that matters is that nothing may block loop():
//   network outages are handled by retrying later, never by waiting, so the watering watchdog always runs.
//
//------------------------------------------------------------------------------------------------------------------
//
//   Jorge Albuquerque (2024) - https://linkedin.com/in/jorgealbuquerque
//   https://www.jorgealbuquerque.com
//
//------------------------------------------------------------------------------------------------------------------
//
// Configuration
//
// Wi-fi and MQTT credentials: never write them in this file. Copy "secrets.example.h" to "secrets.h" (ignored by git)
// and fill it in.
//
// Other options: edit the values below, or define them in "secrets.h" too, which takes precedence.
//
//------------------------------------------------------------------------------------------------------------------
#if !defined(GARDENINO_IGNORE_SECRETS) && __has_include("secrets.h")
  #include "secrets.h"
#endif

// debug flags
#ifndef DEBUG_MODE
  #define DEBUG_MODE false                  // true to print debug messages on the serial monitor
#endif
#ifndef WIRING_TEST_MODE
  #define WIRING_TEST_MODE false            // true to test relays and sensor from the serial monitor (no network)
#endif
#ifndef SERIAL_BAUDRATE
  #define SERIAL_BAUDRATE 115200            // serial monitor baud rate (DEBUG_MODE and WIRING_TEST_MODE only)
#endif

// optional hardware and features
#ifndef USE_WATERING_WATCHDOG
  #define USE_WATERING_WATCHDOG true        // true to set a watering time limit
#endif
#ifndef USE_MOISTURE_SENSOR
  #define USE_MOISTURE_SENSOR true          // false if there is no moisture sensor
#endif
#ifndef USE_BUILTIN_BLINKING_LED
  #define USE_BUILTIN_BLINKING_LED false    // true to disable relay #8 and blink the NodeMCU led (D4) instead
#endif

// Wi-fi setup: the credentials come from "secrets.h"
#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD)
  #if (WIRING_TEST_MODE == true)
    // the wiring test does not use the network
    #undef WIFI_SSID
    #undef WIFI_PASSWORD
    #define WIFI_SSID ""
    #define WIFI_PASSWORD ""
  #else
    #error "Wi-fi credentials not found: copy secrets.example.h to secrets.h and fill it in (see README)"
  #endif
#endif

// MQTT setup: the credentials come from "secrets.h" (nullptr: the broker accepts anonymous clients)
#ifndef MQTT_BROKER_ADDRESS
  #define MQTT_BROKER_ADDRESS "192.168.68.10"
#endif
#ifndef MQTT_BROKER_PORT
  #define MQTT_BROKER_PORT 1883
#endif
#ifndef MQTT_USERNAME
  #define MQTT_USERNAME nullptr
#endif
#ifndef MQTT_PASSWORD
  #define MQTT_PASSWORD nullptr
#endif

// MQTT identity: must be unique for each gardenino on the same broker
#ifndef MQTT_DEVICE_ID
  #define MQTT_DEVICE_ID "gardenino_12fmo43iowerwe2"
#endif
#ifndef MQTT_COMMAND_TOPIC
  #define MQTT_COMMAND_TOPIC "gardenino/cmd"
#endif
#ifndef MQTT_STATUS_TOPIC
  #define MQTT_STATUS_TOPIC "gardenino/state"
#endif
#ifndef MQTT_AVAILABILITY_TOPIC
  #define MQTT_AVAILABILITY_TOPIC "gardenino/available"
#endif

// soil moisture thresholds, as raw sensor readings: 0 (totally wet) to 1023 (totally dry)
#ifndef SOIL_WET
  #define SOIL_WET 450                      // below this value the soil is "wet"
#endif
#ifndef SOIL_DRY
  #define SOIL_DRY 750                      // above this value the soil is "dry"
#endif

// intervals (milliseconds)
#ifndef WATERING_WATCHDOG_INTERVAL
  #define WATERING_WATCHDOG_INTERVAL 300000 // watering time limit (5 min)
#endif
#ifndef MOISTURE_SENSOR_INTERVAL
  #define MOISTURE_SENSOR_INTERVAL 30000    // maximum age of a published moisture reading (30 s)
#endif
#ifndef MQTT_STATUS_UPDATE_TIME
  #define MQTT_STATUS_UPDATE_TIME 120000    // periodic state update (2 min)
#endif
#ifndef MQTT_AVAILABILITY_TIME
  #define MQTT_AVAILABILITY_TIME 60000      // periodic "online" message (1 min)
#endif
#ifndef MQTT_RECONNECT_INTERVAL
  #define MQTT_RECONNECT_INTERVAL 5000      // time between attempts to reach the broker (5 s)
#endif
#ifndef WIFI_RECONNECT_INTERVAL
  #define WIFI_RECONNECT_INTERVAL 60000     // time between Wi-fi restarts while disconnected (1 min)
#endif

//------------------------------------------------------------------------------------------------------------------
//
// libraries
//
//------------------------------------------------------------------------------------------------------------------
#include <ctype.h>
#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>

#if (DEBUG_MODE == true)
  #define DEBUG_LOG(format, ...) Serial.printf_P(PSTR(format "\n"), ##__VA_ARGS__)
#else
  #define DEBUG_LOG(format, ...) do {} while (0)
#endif

static_assert(SOIL_WET < SOIL_DRY, "SOIL_WET must be lower than SOIL_DRY");

//------------------------------------------------------------------------------------------------------------------
//
// hardware
//
//------------------------------------------------------------------------------------------------------------------
constexpr uint8_t MOISTURE_SENSOR_PIN = A0;

// relays are active LOW
constexpr uint8_t RELAY_PINS[] = {
  D1,   // relay #1: watering solenoid valve
  D2,   // relay #2: garden lights
  D5,   // relay #3: light flood 1 (garden)
  D6,   // relay #4: light flood 2 (neighbor)
  D7,   // relay #5: free
  D3,   // relay #6: free (the board does not boot if D3 is held LOW)
  D0,   // relay #7: free
  D4    // relay #8: free (shared with the built-in led; the board does not boot if D4 is held LOW)
};
constexpr uint8_t RELAY_COUNT = sizeof(RELAY_PINS) / sizeof(RELAY_PINS[0]);
constexpr uint8_t WATERING_RELAY = 0;
constexpr uint8_t LED_RELAY = 7;

constexpr uint32_t RELAY_SETTLE_TIME = 50;        // pause between relay switches, limits the inrush current
constexpr uint32_t BLINK_INTERVAL = 1000;
constexpr uint32_t LOOP_INTERVAL = 10;            // lets the Wi-fi stack run

// network calls are synchronous: these limits keep a dead broker from holding loop() for long
constexpr uint16_t NETWORK_TIMEOUT_SECONDS = 2;
constexpr uint16_t MQTT_BUFFER_SIZE = 512;        // the state message alone nearly fills the default (256)
constexpr size_t STATE_MESSAGE_SIZE = 256;        // longest state message: 226 characters
constexpr size_t COMMAND_SIZE = 32;

// options stored at the EEPROM: signature on the high bits, one option on each low bit
constexpr int CONFIG_ADDRESS = 0;
constexpr uint8_t CONFIG_SIGNATURE = 0xA0;
constexpr uint8_t CONFIG_SIGNATURE_MASK = 0xF8;
constexpr uint8_t CONFIG_MOISTURE_SENSOR_BIT = 1;
constexpr uint8_t CONFIG_WATCHDOG_BIT = 2;

//------------------------------------------------------------------------------------------------------------------
//
// MQTT commands
//
//------------------------------------------------------------------------------------------------------------------
struct RelayCommand {
  const char* payload;
  uint8_t relay;
  bool state;
};

const RelayCommand RELAY_COMMANDS[] = {
  {"relay 1 on", 0, true},         {"relay 1 off", 0, false},
  {"relay 2 on", 1, true},         {"relay 2 off", 1, false},
  {"relay 3 on", 2, true},         {"relay 3 off", 2, false},
  {"relay 4 on", 3, true},         {"relay 4 off", 3, false},
  {"relay 5 on", 4, true},         {"relay 5 off", 4, false},
  {"relay 6 on", 5, true},         {"relay 6 off", 5, false},
  {"relay 7 on", 6, true},         {"relay 7 off", 6, false},
  {"relay 8 on", 7, true},         {"relay 8 off", 7, false},
  // aliases
  {"watering", 0, true},
  {"light on", 1, true},           {"light off", 1, false},
  {"light flood 1 on", 2, true},   {"light flood 1 off", 2, false},
  {"light flood 2 on", 3, true},   {"light flood 2 off", 3, false},
};

//------------------------------------------------------------------------------------------------------------------
//
// internal states (globals)
//
//------------------------------------------------------------------------------------------------------------------
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool relayStates[RELAY_COUNT] = {};
bool moistureSensorEnabled = true;
bool wateringWatchdogEnabled = true;
bool statePending = false;                        // there are changes to publish
uint8_t soilMoisture = 0;                         // percentage: 0 (dry) to 100 (wet)
uint16_t soilReading = SOIL_DRY;                  // raw sensor reading: lower is wetter

uint32_t wateringStartTime = 0;
uint32_t lastMoistureTime = 0;
uint32_t lastAvailabilityTime = 0;
uint32_t lastStateTime = 0;
uint32_t lastWiFiAttemptTime = 0;
uint32_t lastMqttAttemptTime = 0;

//------------------------------------------------------------------------------------------------------------------
//
// prototypes
//
//------------------------------------------------------------------------------------------------------------------
void beginWiFi();
void maintainConnection();
void connectMQTT();
void onMessage(char* topic, byte* payload, unsigned int length);
bool executeCommand(const char* command);
void publishAvailability();
void publishState();
void enforceWateringLimit();
void blinkLed();
void setRelay(uint8_t relay, bool state);
void writeRelay(uint8_t relay, bool state);
void readMoistureSensor();
void loadConfig();
void saveConfig();
void wiringTest();
char readOption();
void testMoistureSensor();
void testRelays();
bool elapsed(uint32_t since, uint32_t interval);
const char* onOff(bool state);

//------------------------------------------------------------------------------------------------------------------
//
// main
//
//------------------------------------------------------------------------------------------------------------------
void setup() {
  // The relays come first and are set to off *before* the pins become outputs: the output register is LOW after
  // a reset, so the opposite order would energize every relay (and open the valve) for an instant.
  for (uint8_t relay = 0; relay < RELAY_COUNT; relay++) {
    writeRelay(relay, false);
    pinMode(RELAY_PINS[relay], OUTPUT);
  }

  #if (DEBUG_MODE == true || WIRING_TEST_MODE == true)
    Serial.begin(SERIAL_BAUDRATE);
  #endif

  #if (WIRING_TEST_MODE == false)
    loadConfig();
    readMoistureSensor();

    wifiClient.setTimeout(NETWORK_TIMEOUT_SECONDS * 1000);
    mqtt.setServer(MQTT_BROKER_ADDRESS, MQTT_BROKER_PORT);
    mqtt.setSocketTimeout(NETWORK_TIMEOUT_SECONDS);
    mqtt.setBufferSize(MQTT_BUFFER_SIZE);
    mqtt.setCallback(onMessage);

    beginWiFi();
    lastMqttAttemptTime = millis() - MQTT_RECONNECT_INTERVAL;  // first attempt as soon as there is Wi-fi
  #endif
}

void loop() {
  #if (WIRING_TEST_MODE == true)
    wiringTest();
  #else
    // local safety first: it must not depend on the network
    enforceWateringLimit();
    blinkLed();

    maintainConnection();

    // receives commands (at most one at a time); false while disconnected
    if (mqtt.loop()) {
      if (elapsed(lastAvailabilityTime, MQTT_AVAILABILITY_TIME))
        publishAvailability();
      if (statePending || elapsed(lastStateTime, MQTT_STATUS_UPDATE_TIME))
        publishState();
    }

    delay(LOOP_INTERVAL);
  #endif
}

//------------------------------------------------------------------------------------------------------------------
//
// network
//
//------------------------------------------------------------------------------------------------------------------
void beginWiFi() {
  //
  // starts connecting to the Wi-fi network, without waiting for the result
  //
  DEBUG_LOG("connecting to wifi network: %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWiFiAttemptTime = millis();
}

void maintainConnection() {
  //
  // Restores the Wi-fi and MQTT connections when needed: a single attempt per call, spaced by the retry
  // intervals, so that loop() keeps running during an outage.
  //
  if (WiFi.status() != WL_CONNECTED) {
    // the wifi stack reconnects by itself: restarting it is only a fallback
    if (elapsed(lastWiFiAttemptTime, WIFI_RECONNECT_INTERVAL))
      beginWiFi();
    return;
  }
  lastWiFiAttemptTime = millis();

  if (!mqtt.connected() && elapsed(lastMqttAttemptTime, MQTT_RECONNECT_INTERVAL)) {
    connectMQTT();
    lastMqttAttemptTime = millis();
  }
}

void connectMQTT() {
  //
  // tries to connect to the MQTT broker (once)
  //
  DEBUG_LOG("connecting to MQTT broker: %s (ip address: %s)", MQTT_BROKER_ADDRESS, WiFi.localIP().toString().c_str());

  // last will: the broker publishes "offline" if this device vanishes
  if (!mqtt.connect(MQTT_DEVICE_ID, MQTT_USERNAME, MQTT_PASSWORD, MQTT_AVAILABILITY_TOPIC, 1, true, "offline")) {
    DEBUG_LOG("MQTT connection failed (state %d), retrying later", mqtt.state());
    return;
  }
  DEBUG_LOG("MQTT broker connected!");

  // Discards any command retained at the broker, before subscribing: it would be executed again at every
  // reconnection, e.g. reopening the valve that the watchdog has just closed.
  mqtt.publish(MQTT_COMMAND_TOPIC, "", true);
  mqtt.subscribe(MQTT_COMMAND_TOPIC);

  publishAvailability();
  statePending = true;
}

void publishAvailability() {
  mqtt.publish(MQTT_AVAILABILITY_TOPIC, "online", true);
  lastAvailabilityTime = millis();
}

void publishState() {
  //
  // publishes the device state as json
  //
  if (elapsed(lastMoistureTime, MOISTURE_SENSOR_INTERVAL))
    readMoistureSensor();

  const char* soil = "ok";
  if (soilReading < SOIL_WET)
    soil = "wet";
  else if (soilReading > SOIL_DRY)
    soil = "dry";

  char message[STATE_MESSAGE_SIZE] = "{";
  size_t length = 1;
  for (uint8_t relay = 0; relay < RELAY_COUNT; relay++)
    length += snprintf(message + length, sizeof(message) - length, "\"relay_%u\": \"%s\", ",
                       relay + 1u, onOff(relayStates[relay]));
  snprintf(message + length, sizeof(message) - length,
           "\"sensor\": \"%s\", \"watchdog\": \"%s\", \"moisture\": %u, \"cond\": %u, \"soil\": \"%s\"}",
           onOff(moistureSensorEnabled), onOff(wateringWatchdogEnabled), soilMoisture, soilReading, soil);

  if (mqtt.publish(MQTT_STATUS_TOPIC, message)) {
    DEBUG_LOG("mqtt update: %s", message);
  } else {
    // not retried here: the state is published again after a reconnection and at the next periodic update
    DEBUG_LOG("mqtt update failed");
  }
  statePending = false;
  lastStateTime = millis();
}

//------------------------------------------------------------------------------------------------------------------
//
// commands
//
//------------------------------------------------------------------------------------------------------------------
void onMessage(char* /* topic */, byte* payload, unsigned int length) {
  //
  // On MQTT message (called by mqtt.loop())
  //
  // The payload lives in the buffer that PubSubClient also uses for sending, therefore: it is copied, and the
  // resulting state is published later by loop() instead of from inside this callback.
  //
  char command[COMMAND_SIZE];
  if (length >= sizeof(command)) {
    DEBUG_LOG("mqtt command ignored: too long (%u)", length);
    return;
  }
  memcpy(command, payload, length);
  command[length] = '\0';

  if (executeCommand(command)) {
    DEBUG_LOG("mqtt command: [%s]", command);
    statePending = true;
  } else {
    DEBUG_LOG("mqtt command ignored: unknown [%s]", command);
  }
}

bool executeCommand(const char* command) {
  //
  // executes a command; returns false if it is unknown
  //
  for (const RelayCommand& relayCommand : RELAY_COMMANDS) {
    if (strcmp(command, relayCommand.payload) == 0) {
      setRelay(relayCommand.relay, relayCommand.state);
      return true;
    }
  }

  if (strcmp(command, "relays on") == 0 || strcmp(command, "relays off") == 0) {
    bool state = strcmp(command, "relays on") == 0;
    for (uint8_t relay = 0; relay < RELAY_COUNT; relay++)
      setRelay(relay, state);
  } else if (strcmp(command, "sensor on") == 0) {
    moistureSensorEnabled = true;
    saveConfig();
    readMoistureSensor();
  } else if (strcmp(command, "sensor off") == 0) {
    moistureSensorEnabled = false;
    saveConfig();
  } else if (strcmp(command, "watchdog on") == 0) {
    wateringWatchdogEnabled = true;
    saveConfig();
  } else if (strcmp(command, "watchdog off") == 0) {
    wateringWatchdogEnabled = false;
    saveConfig();
  } else if (strcmp(command, "refresh") == 0) {
    readMoistureSensor();
  } else {
    return false;
  }
  return true;
}

//------------------------------------------------------------------------------------------------------------------
//
// relays, sensor and led
//
//------------------------------------------------------------------------------------------------------------------
void enforceWateringLimit() {
  //
  // watering watchdog: closes the valve when the time limit is reached
  //
  #if (USE_WATERING_WATCHDOG == true)
    if (wateringWatchdogEnabled && relayStates[WATERING_RELAY]
        && elapsed(wateringStartTime, WATERING_WATCHDOG_INTERVAL)) {
      DEBUG_LOG("watering watchdog: time limit reached");
      setRelay(WATERING_RELAY, false);
    }
  #endif
}

void setRelay(uint8_t relay, bool state) {
  //
  // turns a relay on/off, unless it is a request for watering a wet soil
  //
  // parameters:
  //     relay          relay index: [0, 7]
  //     state          true for turn on, false for turn off
  //
  if (relay >= RELAY_COUNT || relayStates[relay] == state)
    return;

  #if (USE_BUILTIN_BLINKING_LED == true)
    if (relay == LED_RELAY)
      return;
  #endif

  if (relay == WATERING_RELAY && state) {
    #if (USE_MOISTURE_SENSOR == true)
      if (moistureSensorEnabled) {
        readMoistureSensor();
        if (soilReading < SOIL_WET) {
          DEBUG_LOG("watering blocked: the soil is wet (%u)", soilReading);
          return;
        }
      }
    #endif
    wateringStartTime = millis();
  }

  writeRelay(relay, state);
  relayStates[relay] = state;
  statePending = true;
  delay(RELAY_SETTLE_TIME);
}

void writeRelay(uint8_t relay, bool state) {
  digitalWrite(RELAY_PINS[relay], state ? LOW : HIGH);
}

void readMoistureSensor() {
  //
  // Reads the soil moisture sensor. The raw reading grows as the soil dries:
  //
  //    0 ........ SOIL_WET ........ SOIL_DRY ........ 1023
  //       "wet"              "ok"              "dry"
  //
  #if (USE_MOISTURE_SENSOR == true)
    soilReading = constrain(analogRead(MOISTURE_SENSOR_PIN), 0, 1024);
    // as percentage, rounded down: 100 (wet) to 0 (dry)
    soilMoisture = 100 - (soilReading * 100UL + 1023) / 1024;
  #endif
  lastMoistureTime = millis();
}

void blinkLed() {
  //
  // heartbeat: toggles the built-in led every second
  //
  #if (USE_BUILTIN_BLINKING_LED == true)
    static uint32_t lastBlinkTime = 0;
    static bool on = false;
    if (elapsed(lastBlinkTime, BLINK_INTERVAL)) {
      on = !on;
      writeRelay(LED_RELAY, on);  // same pin and logic level: active LOW
      lastBlinkTime = millis();
    }
  #endif
}

//------------------------------------------------------------------------------------------------------------------
//
// persistent options
//
//------------------------------------------------------------------------------------------------------------------
void loadConfig() {
  //
  // loads the options from the EEPROM; keeps everything enabled if nothing was saved yet
  //
  EEPROM.begin(CONFIG_ADDRESS + 1);
  uint8_t config = EEPROM.read(CONFIG_ADDRESS);
  bool valid = (config & CONFIG_SIGNATURE_MASK) == CONFIG_SIGNATURE;

  moistureSensorEnabled = !valid || bitRead(config, CONFIG_MOISTURE_SENSOR_BIT);
  wateringWatchdogEnabled = !valid || bitRead(config, CONFIG_WATCHDOG_BIT);
  DEBUG_LOG("configuration loaded: sensor %s, watchdog %s", onOff(moistureSensorEnabled),
            onOff(wateringWatchdogEnabled));
}

void saveConfig() {
  //
  // saves the options to the EEPROM (emulated: the flash is only written on commit, if something has changed)
  //
  uint8_t config = CONFIG_SIGNATURE;
  if (moistureSensorEnabled)
    bitSet(config, CONFIG_MOISTURE_SENSOR_BIT);
  if (wateringWatchdogEnabled)
    bitSet(config, CONFIG_WATCHDOG_BIT);

  EEPROM.write(CONFIG_ADDRESS, config);
  if (EEPROM.commit()) {
    DEBUG_LOG("configuration saved: 0x%02X", config);
  } else {
    DEBUG_LOG("configuration not saved: flash write failed");
  }
}

//------------------------------------------------------------------------------------------------------------------
//
// wiring test (serial monitor)
//
//------------------------------------------------------------------------------------------------------------------
#if (WIRING_TEST_MODE == true)
void wiringTest() {
  Serial.println(F("WIRING TEST MODE"));
  Serial.println(F("1) Soil moisture sensor"));
  Serial.println(F("2) Relays"));
  Serial.println(F("Select one option [1-2]:"));

  switch (readOption()) {
    case '1':
      testMoistureSensor();
      break;
    case '2':
      testRelays();
      break;
    default:
      Serial.println(F("Invalid option: [1-2]"));
      break;
  }
}

char readOption() {
  //
  // waits for a character, skipping spaces and line endings
  //
  while (true) {
    while (Serial.available() == 0)
      delay(50);
    char option = Serial.read();
    if (!isspace(option))
      return option;
  }
}

void testMoistureSensor() {
  //
  // prints the sensor reading every second, until something is sent
  //
  Serial.println(F("(send any character to stop)"));
  do {
    readMoistureSensor();
    Serial.printf_P(PSTR("Soil moisture: %u%% [%u]\n"), soilMoisture, soilReading);
    delay(1000);
    while (isspace(Serial.peek()))
      Serial.read();
  } while (Serial.available() == 0);
  Serial.read();
}

void testRelays() {
  //
  // pulses each relay twice, regardless of the soil moisture
  //
  for (uint8_t relay = 0; relay < RELAY_COUNT; relay++) {
    Serial.printf_P(PSTR("Relay #%u\n"), relay + 1u);
    for (uint8_t pulse = 0; pulse < 2; pulse++) {
      writeRelay(relay, true);
      delay(1500);
      writeRelay(relay, false);
      delay(1500);
    }
  }
}
#endif

//------------------------------------------------------------------------------------------------------------------
//
// helpers
//
//------------------------------------------------------------------------------------------------------------------
bool elapsed(uint32_t since, uint32_t interval) {
  // unsigned arithmetic: also correct when millis() rolls over (every 49.7 days)
  return static_cast<uint32_t>(millis()) - since >= interval;
}

const char* onOff(bool state) {
  return state ? "on" : "off";
}
