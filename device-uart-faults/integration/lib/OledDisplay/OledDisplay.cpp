#include <Wire.h>
#include "OledDisplay.h"

OledDisplay::OledDisplay(int width, int height, int address) {
    _width = width;
    _height = height;
    _address = address;
    _display = new Adafruit_SSD1306(_width, _height, &Wire, -1);
}

bool OledDisplay::begin(int sda_pin, int scl_pin) {
    Wire.begin(sda_pin, scl_pin);

    if(!_display->begin(SSD1306_SWITCHCAPVCC, _address)) {
        return false;
    }

    _display->clearDisplay();
    _display->display();
    return true;
}

void OledDisplay::showMessage(String title, String body) {
    _display->clearDisplay();

    // Draw Title Bar
    _display->setTextSize(2);
    _display->setTextColor(SSD1306_WHITE);
    _display->setCursor(2, 1);
    _display->println(title);

    // Draw Body Text
    _display->setTextSize(1);
    _display->setTextColor(SSD1306_WHITE);
    _display->setCursor(2, 17);
    _display->println(body);

    _display->display();
}
