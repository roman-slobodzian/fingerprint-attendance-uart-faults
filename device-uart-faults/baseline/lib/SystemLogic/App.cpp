#include "App.h"

void App::setup() {
    // 1. Hardware Initialization
    // (Ensure pointers are set in main.cpp before calling this)
    pinMode(touchPin, INPUT);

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
    mqtt->connectWiFi();
    mqtt->setup();

    // Register handlers
    mqtt->registerHandler("NEW_FINGERPRINT", [this](JsonVariant payload) {
        int employeeId = payload["employeeId"].as<int>();
        Serial.printf("Starting enrollment for: %d\n", employeeId);
        // TODO: Trigger enrollment logic (e.g., changeState(&enrollmentState))
    });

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
    mqtt->loop();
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
