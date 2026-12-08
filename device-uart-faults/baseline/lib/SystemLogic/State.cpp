#include "State.h"
#include <Arduino.h>

// 1. Idle: Waiting for touch
class IdleState : public State {
public:
    void enter() override;
    void update() override;
    void exit() override;
};

// 2. Scanning: Managing the sensor loop
class ScanningState : public State {
    unsigned long startTime;
    const unsigned long TIMEOUT_MS = 3000;
public:
    void enter() override;
    void update() override;
    void exit() override;
};

// 3. Processing: Searching the DB
class ProcessingState : public State {
public:
    void enter() override;
    void update() override;
    void exit() override;
};
