#pragma once

#ifdef METHOD_VARIANT
#include "FailSafeFingerprint.h"
#include "Adafruit_Fingerprint.h" // constants only; no driver implementation linked

static failsafe::Config hostConfig() {
  failsafe::Config config;
  config.capacity = 163; // same search extent as stock fingerFastSearch()
  return config;
}
static failsafe::Checks hostChecks() {
  // Cumulative ablation: framing -> checksum -> schema -> gate -> full.
  return {METHOD_VARIANT >= 1, METHOD_VARIANT >= 2,
          METHOD_VARIANT >= 3, METHOD_VARIANT >= 4};
}

class Subject {
public:
  explicit Subject(Stream *stream) : method(*stream, hostConfig(), hostChecks()) {}
  failsafe::Fingerprint method;
  uint16_t fingerID = 0xFFFF;
  uint16_t confidence = 0;
  failsafe::Status last;
  uint8_t getImage() { invalidate(); return map(method.capture()); }
  uint8_t image2Tz() { invalidate(); return map(method.convert()); }
  uint8_t fingerFastSearch() {
    invalidate();
    auto decision = method.search();
    if (decision.accepted()) {
      fingerID = decision.id;
      confidence = decision.score;
    }
    return map(decision.status);
  }
  const char *reason() const { return failsafe::errorName(last.error); }

private:
  void invalidate() { fingerID = 0xFFFF; confidence = 0; }
  uint8_t map(failsafe::Status status) {
    last = status;
    if (status.error == failsafe::Error::None || status.error == failsafe::Error::Sensor)
      return status.sensorStatus;
    return status.error == failsafe::Error::Timeout ? FINGERPRINT_TIMEOUT : FINGERPRINT_BADPACKET;
  }
};
#else
#include "Adafruit_Fingerprint.h"
using Subject = Adafruit_Fingerprint;
#endif
