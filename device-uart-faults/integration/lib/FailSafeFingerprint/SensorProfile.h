#pragma once
#include "FailSafeFingerprint.h"
// Generated from recorded R503-S captures; out/measured-profile.json.
static constexpr int ACCESS_GRANTED_PIN = 2;
inline failsafe::Config measuredSensorProfile() {
    failsafe::Config c;
    c.capacity = 150;
    c.searchCommand = 0x04;
    c.notFoundPayloadBytes = 5;
    c.timeoutMs = 1000;
    c.recoveryGuardMs = 650;
    c.quietMs = 20;
    c.recoveryLimitMs = 850;
    return c;
}
