// PubSubClient 2.8 look-alike wired to an in-memory broker. It keeps the library behaviours the
// firmware depends on: bounded packet size, one incoming message per loop(), blocking connect().
#pragma once

#include <map>
#include <vector>

#include "ESP8266WiFi.h"

namespace sim {

struct Message {
  std::string topic, payload;
  bool retained;
};

struct Broker {
  bool up = true;
  bool session = false;             // is the device connected?
  std::vector<std::string> subscriptions;
  std::map<std::string, std::string> retained;
  std::deque<Message> toDevice;
  std::vector<Message> fromDevice;  // everything the device published
  std::string willTopic, willPayload;
  bool willRetained = false;

  void route(const Message& message) {
    if (message.retained) {
      if (message.payload.empty()) retained.erase(message.topic);
      else retained[message.topic] = message.payload;
    }
    for (const auto& topic : subscriptions)
      if (session && topic == message.topic) toDevice.push_back(message);
  }
  // a client such as Home Assistant publishes a message
  void publish(const std::string& topic, const std::string& payload, bool retain = false) {
    route({topic, payload, retain});
  }
  // the device vanishes without a DISCONNECT: the broker publishes its last will
  void dropDevice() {
    session = false;
    subscriptions.clear();
    toDevice.clear();
    if (!willTopic.empty()) route({willTopic, willPayload, willRetained});
  }
  std::vector<std::string> payloadsOn(const std::string& topic) const {
    std::vector<std::string> payloads;
    for (const auto& message : fromDevice)
      if (message.topic == topic) payloads.push_back(message.payload);
    return payloads;
  }
};
inline Broker broker;
inline uint32_t failedConnectMs = 5000;  // a refused/timed out connection blocks this long

}  // namespace sim

class PubSubClient {
 public:
  typedef void (*Callback)(char*, uint8_t*, unsigned int);

  explicit PubSubClient(WiFiClient&) {}
  void setServer(const char*, uint16_t) {}
  void setCallback(Callback callback) { callback_ = callback; }
  bool setBufferSize(uint16_t size) { bufferSize_ = size; return true; }
  void setSocketTimeout(uint16_t) {}
  int state() { return connected() ? 0 : -2; }

  bool connected() { return sim::broker.session && sim::broker.up && WiFi.status() == WL_CONNECTED; }

  bool connect(const char* id, const char* user, const char* password) {
    return connect(id, user, password, nullptr, 0, false, nullptr);
  }
  bool connect(const char*, const char*, const char*, const char* willTopic, uint8_t, bool willRetain,
               const char* willMessage) {
    if (!sim::broker.up || WiFi.status() != WL_CONNECTED) {
      sim::advance(sim::failedConnectMs);
      return false;
    }
    sim::broker.session = true;
    sim::broker.subscriptions.clear();
    sim::broker.toDevice.clear();
    sim::broker.willTopic = willTopic ? willTopic : "";
    sim::broker.willPayload = willMessage ? willMessage : "";
    sim::broker.willRetained = willRetain;
    return true;
  }
  bool subscribe(const char* topic) {
    sim::broker.subscriptions.push_back(topic);
    auto kept = sim::broker.retained.find(topic);
    if (kept != sim::broker.retained.end()) sim::broker.toDevice.push_back({topic, kept->second, true});
    return true;
  }
  bool publish(const char* topic, const char* payload, bool retain = false) {
    if (!connected() || 5 + 2 + strlen(topic) + strlen(payload) > bufferSize_) return false;
    sim::Message message{topic, payload, retain};
    sim::broker.fromDevice.push_back(message);
    sim::broker.route(message);
    return true;
  }
  bool loop() {
    if (!connected()) return false;
    if (sim::broker.toDevice.empty()) return true;
    sim::Message message = sim::broker.toDevice.front();
    sim::broker.toDevice.pop_front();
    if (callback_ && message.payload.size() + message.topic.size() + 7 <= bufferSize_)
      callback_(&message.topic[0], reinterpret_cast<uint8_t*>(&message.payload[0]), message.payload.size());
    return true;
  }

 private:
  Callback callback_ = nullptr;
  uint16_t bufferSize_ = 256;
};
