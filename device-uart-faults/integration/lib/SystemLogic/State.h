#pragma once

class App; // Forward declaration

class State {
protected:
    App* app = nullptr; // The instance variable you requested

public:
    // Call this once during setup to inject the dependency
    void init(App* context) {
        this->app = context;
    }

    virtual void enter() = 0;
    virtual void update() = 0;
    virtual void exit() = 0;
    virtual ~State() {}
};
