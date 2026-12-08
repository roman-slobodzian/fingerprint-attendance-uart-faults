#pragma once

// Forward declaration of the App class
class App;

// --- BASE STATE ---
class State {
protected:
    App* app = nullptr; // Instance variable for easy access

public:
    // Dependency Injection: Call this once in App::setup()
    void init(App* context) {
        this->app = context;
    }

    // Clean virtual methods (no arguments needed)
    virtual void enter() = 0;
    virtual void update() = 0;
    virtual void exit() = 0;

    virtual ~State() {}
};

// --- CONCRETE STATES ---

// 1. Idle: Waiting for touch
class IdleState : public State {
public:
    void enter() override;
    void update() override;
    void exit() override;
};

// 2. Scanning: Managing the sensor loop
class ScanningState : public State {
private:
    unsigned long startTime;
    const unsigned long TIMEOUT_MS = 3000;

public:
    void enter() override;
    void update() override;
    void exit() override;
};

// 3. Processing: Feature matching and DB search
class ProcessingState : public State {
public:
    void enter() override;
    void update() override;
    void exit() override;
};
