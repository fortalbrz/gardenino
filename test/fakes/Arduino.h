// Host-side stand-in for the parts of the ESP8266 Arduino core used by the sketch.
//
// Time is virtual: only delay() (and the simulated network calls) move the clock, so
// minutes of firmware time run in microseconds and a blocking loop can be detected.
#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <string>

typedef uint8_t byte;

#define F(text) (text)
#define PSTR(text) (text)
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define DEC 10
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define constrain(value, low, high) ((value) < (low) ? (low) : ((value) > (high) ? (high) : (value)))

// NodeMCU 1.0 pin map
static const uint8_t D0 = 16, D1 = 5, D2 = 4, D3 = 0, D4 = 2, D5 = 14, D6 = 12, D7 = 13, A0 = 17;
static const uint8_t LED_BUILTIN = 2, BUILTIN_LED = 2;

namespace sim {

struct Blocked : std::runtime_error {
  Blocked() : std::runtime_error("the firmware blocked past the time budget") {}
};

inline uint32_t now = 0;
inline uint64_t elapsed = 0;  // never wraps, unlike "now"
inline uint64_t deadline = UINT64_MAX;

inline void advance(uint32_t ms) {
  now += ms;
  elapsed += ms;
  if (elapsed > deadline) throw Blocked();
}

const int PIN_COUNT = 18;
inline int latch[PIN_COUNT] = {};         // output register: LOW after reset, as on the chip
inline bool isOutput[PIN_COUNT] = {};
inline int lowTransitions[PIN_COUNT] = {};  // times the pin was actively driven LOW
inline int analogValue = 600;             // soil "ok"

inline void drive(uint8_t pin, bool wasLow) {
  if (isOutput[pin] && latch[pin] == LOW && !wasLow) lowTransitions[pin]++;
}

// the relay board is active LOW
inline bool relayOn(uint8_t pin) { return isOutput[pin] && latch[pin] == LOW; }

}  // namespace sim

inline unsigned long millis() { return sim::now; }
inline void delay(unsigned long ms) { sim::advance(ms); }

inline void digitalWrite(uint8_t pin, uint8_t value) {
  bool wasLow = sim::relayOn(pin);
  sim::latch[pin] = value;
  sim::drive(pin, wasLow);
}

inline void pinMode(uint8_t pin, uint8_t mode) {
  bool wasLow = sim::relayOn(pin);
  sim::isOutput[pin] = (mode == OUTPUT);
  sim::drive(pin, wasLow);
}

inline int analogRead(uint8_t) { return sim::analogValue; }

class FakeSerial {
 public:
  std::string output;        // discarded until begin(), like the real UART
  std::deque<char> input;
  unsigned long baudrate = 0;

  void begin(unsigned long rate) { baudrate = rate; }
  int available() { return static_cast<int>(input.size()); }
  int read() {
    if (input.empty()) return -1;
    char c = input.front();
    input.pop_front();
    return c;
  }
  int peek() { return input.empty() ? -1 : input.front(); }
  void print(const char* text) { if (baudrate) output += text; }
  void println(const char* text = "") { print(text); print("\n"); }
  void printf_P(const char* format, ...) {
    char text[256];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    print(text);
  }
};
inline FakeSerial Serial;
