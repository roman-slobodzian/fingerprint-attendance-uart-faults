#pragma once
#include <Arduino.h>
#include <Adafruit_Fingerprint.h>
#include "OledDisplay.h"
#include "MqttClient.h"
#include "States.h"
#ifdef TERMINAL_FAILSAFE
#include <FailSafeFingerprint.h>
#include <AccessOutput.h>
#endif

class App {
private:
    State* currentState = nullptr;

public:
    // --- STATE INSTANCES ---
    // Allocated automatically when App is created.
    IdleState idleState;
    ScanningState scanningState;
    ProcessingState processingState;

    // --- HARDWARE POINTERS ---
    Adafruit_Fingerprint* finger = nullptr;
#ifdef TERMINAL_FAILSAFE
    failsafe::Fingerprint* safeFinger = nullptr;
    AccessOutput* access = nullptr;
#endif
#if defined(TERMINAL_FAILSAFE) || defined(TERMINAL_TEST_FAULTS)
    uint32_t lastBackgroundUs = 0;
    uint32_t maxBackgroundGapUs = 0;
    uint32_t backgroundCalls = 0;
#endif
    OledDisplay* screen = nullptr;
    MqttClient* mqtt = nullptr;

    // --- CONFIG & SHARED DATA ---
    int touchPin;
    int scannedFingerID = -1;

    // --- METHODS ---
    void setup();
    void update();
    void changeState(State* newState);
};
