#pragma once

#include <cstdint>
#include <vector>

constexpr int OUTPUT = 1;
constexpr int INPUT = 0;
constexpr int HIGH = 1;
constexpr int LOW = 0;

struct FakePinOperation {
  int pin;
  int value;
  bool write;
};

extern std::vector<FakePinOperation> fakePinOperations;
extern uint32_t fakeArduinoMillis;
extern uint32_t fakeMillisAdvanceOnce;

inline unsigned long millis() {
  const uint32_t value = fakeArduinoMillis;
  fakeArduinoMillis += fakeMillisAdvanceOnce;
  fakeMillisAdvanceOnce = 0;
  return value;
}
inline unsigned long micros() { return fakeArduinoMillis * 1000u; }
inline void delay(unsigned long milliseconds) { fakeArduinoMillis += milliseconds; }
inline void pinMode(int pin, int mode) { fakePinOperations.push_back({pin, mode, false}); }
inline void digitalWrite(int pin, int value) { fakePinOperations.push_back({pin, value, true}); }
