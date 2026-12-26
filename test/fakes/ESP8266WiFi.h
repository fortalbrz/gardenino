// Simulated Wi-Fi station: "up" is whether the access point is reachable.
#pragma once

#include "Arduino.h"

enum wl_status_t { WL_IDLE_STATUS = 0, WL_CONNECTED = 3, WL_DISCONNECTED = 7 };
enum WiFiMode_t { WIFI_OFF = 0, WIFI_STA = 1 };

namespace sim {
inline bool wifiUp = true;
inline int wifiBeginCalls = 0;
}  // namespace sim

struct FakeIPAddress {
  std::string toString() const { return "192.168.0.2"; }
};

class FakeWiFi {
 public:
  void mode(WiFiMode_t) {}
  void setAutoReconnect(bool) {}
  void begin(const char*, const char*) { sim::wifiBeginCalls++; }
  wl_status_t status() {
    return sim::wifiBeginCalls > 0 && sim::wifiUp ? WL_CONNECTED : WL_DISCONNECTED;
  }
  FakeIPAddress localIP() { return {}; }
};
inline FakeWiFi WiFi;

class WiFiClient {
 public:
  void setTimeout(unsigned long) {}
};
