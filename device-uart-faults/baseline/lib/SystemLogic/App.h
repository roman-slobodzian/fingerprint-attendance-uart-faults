#pragma once
#include <Arduino.h>
#include <Adafruit_Fingerprint.h>
#include "OledDisplay.h"
#include "MqttClient.h"
#include "States.h"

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
