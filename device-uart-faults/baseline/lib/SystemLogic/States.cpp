#include "App.h"

// ==========================================
// IDLE STATE
// ==========================================
void IdleState::enter() {
    app->screen->showMessage("Ready", "Place Finger");
}

void IdleState::update() {
    if (digitalRead(app->touchPin) == LOW) {
        app->changeState(&app->scanningState);
    }
}

void IdleState::exit() {}


// ==========================================
// SCANNING STATE
// ==========================================
void ScanningState::enter() {
    // Reset timer
    // Note: You need to add 'unsigned long startTime' to ScanningState in States.h if missing
    // or just use a static variable here for simplicity:
    static unsigned long startTime = 0;
    startTime = millis();
    app->screen->showMessage("Scanning", "Hold Still");
}

void ScanningState::update() {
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
}

void ScanningState::exit() {}


// ==========================================
// PROCESSING STATE
// ==========================================
void ProcessingState::enter() {
    app->screen->showMessage("Processing", "Checking...");
}

void ProcessingState::update() {
    // 1. Convert Image to Template
    int result = app->finger->image2Tz();

    if (result != FINGERPRINT_OK) {
        app->screen->showMessage("Error", "Bad Image");
        delay(1000); // Blocking delay is acceptable for error msg
        app->changeState(&app->idleState);
        return;
    }

    // 2. Search Database
    result = app->finger->fingerFastSearch();

    if (result == FINGERPRINT_OK) {
        app->scannedFingerID = app->finger->fingerID;
        // Success!
        Serial.printf("Found ID #%d\n", app->scannedFingerID);
        app->screen->showMessage("Success", String("ID: ") + String(app->scannedFingerID));
        delay(2000);
        app->changeState(&app->idleState);
    } else {
        app->screen->showMessage("Denied", "Not Found");
        delay(2000);
        app->changeState(&app->idleState);
    }
}

void ProcessingState::exit() {}
