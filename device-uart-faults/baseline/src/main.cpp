#include <Arduino.h>
#include "../lib/SystemLogic/App.h"
#include "../lib/MqttClient/MqttClient.h"

// 1. Global Hardware Objects (Static Allocation)
const int FINGERPRINT_RX = 16;  // Connects to Sensor Yellow (TX)
const int FINGERPRINT_TX = 17;  // Connects to Sensor Green (RX)
const int TOUCH_SENSOR_PIN = 4; // Connects to Sensor Blue (Wake)

HardwareSerial serial(2);
Adafruit_Fingerprint fingerSensor = Adafruit_Fingerprint(&serial);
OledDisplay oled;
MqttClient mqtt(WIFI_SSID, WIFI_PASS, MQTT_HOST, 1883, "device_001", MQTT_LOGIN, MQTT_PASS);

// 2. The Application Instance
App app;

void setup() {
    Serial.begin(115200);

    // Hardware Serial Init
    serial.begin(57600, SERIAL_8N1, FINGERPRINT_RX, FINGERPRINT_TX);

    // 3. Inject Dependencies
    app.finger = &fingerSensor;
    app.screen = &oled;
    app.mqtt = &mqtt;
    app.touchPin = TOUCH_SENSOR_PIN;

    // 4. Boot Logic
    app.setup();
}

void loop() {
    app.update();
}
