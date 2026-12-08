#pragma once
#include "MeasuredProfile.h"
#if FP_SUBJECT==0
#include "../../../host-uart-faults/drivers/stock-2.1.3/Adafruit_Fingerprint.h"
#elif FP_SUBJECT==1
#include "../../../host-uart-faults/drivers/pr143-c4e2795/Adafruit_Fingerprint.h"
#else
#include "../../method/FailSafeFingerprint.h"
#endif
struct Outcome { bool accepted=false; uint16_t id=0xFFFF,score=0; uint8_t code=0xFF; const char *reason="sensor-or-driver"; };
static constexpr const char *SUBJECT = FP_SUBJECT==0?"stock":FP_SUBJECT==1?"pr143":"method";
class Subject {
public:
#if FP_SUBJECT==2
  static failsafe::Config config() {
    failsafe::Config c; c.capacity=SENSOR_CAPACITY; c.searchCommand=0x04; c.notFoundPayloadBytes=5; c.timeoutMs=SENSOR_TIMEOUT_MS;
    c.recoveryGuardMs=SENSOR_RECOVERY_GUARD_MS; c.quietMs=SENSOR_QUIET_MS;
    c.recoveryLimitMs=SENSOR_RECOVERY_LIMIT_MS; return c;
  }
  failsafe::Fingerprint implementation;
  explicit Subject(Stream *s):implementation(*s,config()){}
  void prepare() { implementation.recover(); }
  Outcome scan() {
    auto d=implementation.scan(); Outcome o;
    o.accepted=d.accepted(); o.id=d.id; o.score=d.score;
    o.code=d.status.sensorStatus; o.reason=failsafe::errorName(d.status.error); return o;
  }
#else
  Adafruit_Fingerprint implementation;
  explicit Subject(Stream *s):implementation(s){ implementation.capacity=SENSOR_CAPACITY; }
  void prepare() {}
  Outcome scan() {
    Outcome o;
    implementation.fingerID=0xFFFF; implementation.confidence=0;
    o.code=implementation.getImage(); if(o.code) return o;
    o.code=implementation.image2Tz(); if(o.code) return o;
    o.code=implementation.fingerSearch(); o.accepted=o.code==0;
    o.id=implementation.fingerID; o.score=implementation.confidence; return o;
  }
#endif
};
