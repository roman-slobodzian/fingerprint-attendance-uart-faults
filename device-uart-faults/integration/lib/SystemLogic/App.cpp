#include "App.h"

void App::setup() {
    // 1. Hardware Initialization
    // (Ensure pointers are set in main.cpp before calling this)
    pinMode(touchPin, INPUT);
#ifdef TERMINAL_FAILSAFE
    access->begin();
#endif

    // Initialize Screen
    screen->begin();

    // Verify Fingerprint Sensor
    if (finger->verifyPassword()) {
        Serial.println("Fingerprint sensor found!");
    } else {
        Serial.println("Did not find fingerprint sensor :(");
        screen->showMessage("System Error", "Sensor Missing");
        while (1) { delay(1); }
    }

    // 2. MQTT Setup
#ifdef TERMINAL_STANDARD_SEARCH
    finger->capacity = TERMINAL_SENSOR_CAPACITY;
#endif
#ifndef TERMINAL_LAB_OFFLINE
    mqtt->connectWiFi();
    mqtt->setup();

    // Register handlers
    mqtt->registerHandler("NEW_FINGERPRINT", [this](JsonVariant payload) {
        int employeeId = payload["employeeId"].as<int>();
        Serial.printf("Starting enrollment for: %d\n", employeeId);
        // TODO: Trigger enrollment logic (e.g., changeState(&enrollmentState))
    });
#endif

    // 3. DEPENDENCY INJECTION (Critical Step)
    // We pass the pointer to 'this' App instance into the states.
    // This allows the states to access app->finger, app->screen, etc.
    idleState.init(this);
    scanningState.init(this);
    processingState.init(this);

    // 4. Start the State Machine
    changeState(&idleState);
}

void App::update() {
    // Delegate logic to the active state
    if (currentState) {
        currentState->update();
    }

    // Global background tasks (e.g., maintain WiFi/MQTT)
#if defined(TERMINAL_FAILSAFE) || defined(TERMINAL_TEST_FAULTS)
    const uint32_t now = micros();
    const uint32_t gap = lastBackgroundUs ? now-lastBackgroundUs : 0;
    if (gap > maxBackgroundGapUs) maxBackgroundGapUs = gap;
    lastBackgroundUs = now;
    ++backgroundCalls;
    if (gap > 50000) Serial.printf("{\"kind\":\"background-gap\",\"us\":%u,\"max_us\":%u,\"calls\":%u}\n", gap, maxBackgroundGapUs, backgroundCalls);
#endif
#ifndef TERMINAL_LAB_OFFLINE
    mqtt->loop();
#endif
}

void App::changeState(State* newState) {
    // Exit current state
    if (currentState) {
        currentState->exit();
    }

    // Switch
    currentState = newState;

    // Enter new state
    if (currentState) {
        currentState->enter();
    }
}
