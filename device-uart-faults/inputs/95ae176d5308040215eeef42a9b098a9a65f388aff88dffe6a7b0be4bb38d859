#include "App.h"

// ==========================================
// IDLE STATE
// ==========================================
void IdleState::enter() {
#ifdef TERMINAL_TEST_FAULTS
    Serial.printf("{\"kind\":\"state\",\"state\":\"idle\",\"us\":%u}\n", micros());
#endif
#ifdef TERMINAL_FAILSAFE
    app->access->clear();
#endif
#ifdef TERMINAL_TEST_FAULTS
    app->screen->showMessage("UART Test", "Serial scan trigger");
#elif defined(TERMINAL_LAB_OFFLINE)
    app->screen->showMessage("Ready", "Offline / Place Finger");
#else
    app->screen->showMessage("Ready", "Place Finger");
#endif
}

void IdleState::update() {
#ifndef TERMINAL_TEST_FAULTS
    if (digitalRead(app->touchPin) == LOW) {
        app->changeState(&app->scanningState);
    }
#endif
}

void IdleState::exit() {}


// ==========================================
// SCANNING STATE
// ==========================================
void ScanningState::enter() {
#ifdef TERMINAL_TEST_FAULTS
    Serial.printf("{\"kind\":\"state\",\"state\":\"scanning\",\"us\":%u}\n", micros());
#endif
#ifdef TERMINAL_FAILSAFE
    startTime = millis();
    app->scannedFingerID = -1;
    app->access->clear();
    app->screen->showMessage("Scanning", "Hold Still");
#else
    // Reset timer
    // Note: You need to add 'unsigned long startTime' to ScanningState in States.h if missing
    // or just use a static variable here for simplicity:
    static unsigned long startTime = 0;
    startTime = millis();
    app->screen->showMessage("Scanning", "Hold Still");
#endif
}

void ScanningState::update() {
#ifdef TERMINAL_FAILSAFE
    if (uint32_t(millis()-startTime) >= TIMEOUT_MS) {
        app->changeState(&app->idleState);
        return;
    }
    const auto status = app->safeFinger->capture();
    if (status.ok()) app->changeState(&app->processingState);
    else if (status.error != failsafe::Error::Sensor || status.sensorStatus != FINGERPRINT_NOFINGER) {
        Serial.printf("{\"kind\":\"capture-denied\",\"access_granted\":false,\"reason\":\"%s\"}\n", failsafe::errorName(status.error));
        app->screen->showMessage("Denied", "Sensor Fault");
        app->changeState(&app->idleState);
    }
#else
    // We need a timer check here.
    // Since startTime is local in 'enter', let's use a member variable strategy
    // or just checking millis() diff if we stored it.
    // Assuming you defined 'startTime' in States.h as I suggested previously:

    // Check Timeout (e.g. 3 seconds)
    // You need to access the variable defined in your header.
    // If you didn't define it, the simplest fix is to just check the sensor:

    int result = app->finger->getImage();
    if (result == FINGERPRINT_OK) {
        app->changeState(&app->processingState);
    }
    // Optional: Add timeout logic back if you defined the variable in Header
#endif
}

void ScanningState::exit() {}


// ==========================================
// PROCESSING STATE
// ==========================================
void ProcessingState::enter() {
#ifdef TERMINAL_TEST_FAULTS
    Serial.printf("{\"kind\":\"state\",\"state\":\"processing\",\"us\":%u}\n", micros());
#endif
    app->screen->showMessage("Processing", "Checking...");
}

void ProcessingState::update() {
#ifdef TERMINAL_FAILSAFE
    const auto converted = app->safeFinger->convert();
    if (!converted.ok()) {
        app->access->clear();
#ifdef TERMINAL_TEST_FAULTS
        Serial.printf("{\"kind\":\"conversion-denied\",\"access_granted\":false,\"reason\":\"%s\"}\n",failsafe::errorName(converted.error));
#endif
        app->screen->showMessage("Denied", "Conversion Error");
        app->changeState(&app->idleState);
        return;
    }
    const auto decision = app->safeFinger->search();
    app->scannedFingerID = -1;
    app->access->apply(decision);
    if (decision.accepted()) {
        app->scannedFingerID = decision.id;
        app->screen->showMessage("Success", String("ID: ")+String(decision.id));
    } else app->screen->showMessage("Denied", failsafe::errorName(decision.status.error));
    delay(2000);
    app->changeState(&app->idleState);
#else
    // 1. Convert Image to Template
    int result = app->finger->image2Tz();

    if (result != FINGERPRINT_OK) {
#ifdef TERMINAL_TEST_FAULTS
        Serial.printf("{\"kind\":\"comparison-refusal\",\"stage\":\"convert\",\"code\":%d}\n",result);
#endif
        app->screen->showMessage("Error", "Bad Image");
        delay(1000); // Blocking delay is acceptable for error msg
        app->changeState(&app->idleState);
        return;
    }

    // 2. Search Database
#ifdef TERMINAL_STANDARD_SEARCH
    result = app->finger->fingerSearch();
#else
    result = app->finger->fingerFastSearch();
#endif

    if (result == FINGERPRINT_OK) {
        app->scannedFingerID = app->finger->fingerID;
#ifdef TERMINAL_TEST_FAULTS
        Serial.printf("{\"kind\":\"comparison-accept\",\"id\":%u}\n", app->finger->fingerID);
#endif
        // Success!
        Serial.printf("Found ID #%d\n", app->scannedFingerID);
        app->screen->showMessage("Success", String("ID: ") + String(app->scannedFingerID));
        delay(2000);
        app->changeState(&app->idleState);
    } else {
#ifdef TERMINAL_TEST_FAULTS
        Serial.printf("{\"kind\":\"comparison-refusal\",\"stage\":\"search\",\"code\":%d}\n",result);
#endif
        app->screen->showMessage("Denied", "Not Found");
        delay(2000);
        app->changeState(&app->idleState);
    }
#endif
}

void ProcessingState::exit() {}
