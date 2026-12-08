// Minimal host-side stand-in for the Arduino core: only what
// Adafruit_Fingerprint.{h,cpp} needs. Time is virtual: delay() advances the
// clock, so a 1000 ms driver timeout costs no real time.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

typedef bool boolean;

extern uint32_t g_now_ms;
inline void delay(uint32_t ms) { g_now_ms += ms; }
inline uint32_t millis() { return g_now_ms; }

class Stream {
public:
  virtual ~Stream() {}
  virtual int available() = 0;
  virtual int read() = 0;
  virtual size_t write(uint8_t b) = 0;
};

class HardwareSerial : public Stream {
public:
  virtual void begin(unsigned long) {}
};
