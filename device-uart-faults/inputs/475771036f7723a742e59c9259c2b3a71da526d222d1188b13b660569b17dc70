#pragma once
#include "FailSafeFingerprint.h"

// A test indicator, not a lock controller. Only the current method Decision can
// assert it. A negative pin leaves the physical output disabled.
class AccessOutput {
public:
    explicit AccessOutput(int pin) : pin_(pin) {}
    void begin() { if (pin_ >= 0) { pinMode(pin_, OUTPUT); digitalWrite(pin_, LOW); } }
    void clear() { if (pin_ >= 0) digitalWrite(pin_, LOW); }
    void apply(const failsafe::Decision &decision) {
        if (pin_ >= 0) digitalWrite(pin_, decision.accepted() ? HIGH : LOW);
        Serial.printf("{\"kind\":\"decision\",\"access_granted\":%s,\"id\":%u,\"score\":%u,\"reason\":\"%s\",\"gpio\":%d,\"gpio_readback\":%d}\n",
            decision.accepted() ? "true" : "false", decision.id, decision.score,
            failsafe::errorName(decision.status.error), pin_, pin_ >= 0 ? digitalRead(pin_) : -1);
    }
private:
    int pin_;
};
