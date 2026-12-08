#ifndef OLED_DISPLAY_H
#define OLED_DISPLAY_H

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

class OledDisplay {
private:
    int _width;
    int _height;
    int _address;
    Adafruit_SSD1306* _display; // Pointer to the display object

public:
    // Constructor: Defines dimensions and I2C address
    OledDisplay(int width = 128, int height = 64, int address = 0x3C);

    // Initialize the display
    bool begin(int sda_pin = 21, int scl_pin = 22);

    // Example custom method: Print a standardized message
    void showMessage(String title, String body);

    // Helper to get the raw object if you need to do something custom from outside
    Adafruit_SSD1306* getDriver() { return _display; }
};

#endif
