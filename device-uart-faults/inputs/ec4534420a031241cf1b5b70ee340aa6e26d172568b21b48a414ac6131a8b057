#include <Arduino.h>
#include "../lib/SystemLogic/App.h"
#include "../lib/MqttClient/MqttClient.h"
#ifdef TERMINAL_FAILSAFE
#include <SensorProfile.h>
#endif
#ifdef TERMINAL_TEST_FAULTS
#include <FaultStream.h>
#endif

// 1. Global Hardware Objects (Static Allocation)
const int FINGERPRINT_RX = 16;  // Connects to Sensor Yellow (TX)
const int FINGERPRINT_TX = 17;  // Connects to Sensor Green (RX)
const int TOUCH_SENSOR_PIN = 4; // Connects to Sensor Blue (Wake)

HardwareSerial serial(2);
#ifdef TERMINAL_TEST_FAULTS
FaultStream testStream(serial);
Adafruit_Fingerprint fingerSensor = Adafruit_Fingerprint(static_cast<Stream*>(&testStream));
#else
Adafruit_Fingerprint fingerSensor = Adafruit_Fingerprint(&serial);
#endif
#ifdef TERMINAL_FAILSAFE
#ifdef TERMINAL_TEST_FAULTS
failsafe::Fingerprint safeSensor(testStream, measuredSensorProfile());
#else
failsafe::Fingerprint safeSensor(serial, measuredSensorProfile());
#endif
AccessOutput accessOutput(ACCESS_GRANTED_PIN);
#endif
OledDisplay oled;
#ifdef TERMINAL_LAB_OFFLINE
MqttClient mqtt("", "", "", 1883, "device_lab", "", "");
#else
MqttClient mqtt(WIFI_SSID, WIFI_PASS, MQTT_HOST, 1883, "device_001", MQTT_LOGIN, MQTT_PASS);
#endif

// 2. The Application Instance
App app;

void setup() {
    Serial.begin(115200);
#ifdef TERMINAL_TEST_FAULTS
    pinMode(2, OUTPUT);
    digitalWrite(2, LOW);
#endif

    // Hardware Serial Init
    serial.begin(57600, SERIAL_8N1, FINGERPRINT_RX, FINGERPRINT_TX);

    // 3. Inject Dependencies
    app.finger = &fingerSensor;
#ifdef TERMINAL_FAILSAFE
    app.safeFinger = &safeSensor;
    app.access = &accessOutput;
#endif
    app.screen = &oled;
    app.mqtt = &mqtt;
    app.touchPin = TOUCH_SENSOR_PIN;

    // 4. Boot Logic
    app.setup();
#if defined(TERMINAL_LAB_OFFLINE) && !defined(TERMINAL_TEST_FAULTS)
    // Read-only startup observations; the method keeps its trusted profile.
    const uint8_t parametersStatus = fingerSensor.getParameters();
    const uint8_t countStatus = fingerSensor.getTemplateCount();
    Serial.printf("{\"kind\":\"live-ready\",\"mode\":\"method_offline\",\"parameters_status\":%u,\"capacity_reported\":%u,\"count_status\":%u,\"template_count_reported\":%u,\"access_gpio\":2}\n",parametersStatus,fingerSensor.capacity,countStatus,fingerSensor.templateCount);
#endif
#ifdef TERMINAL_TEST_FAULTS
    Serial.println("{\"kind\":\"terminal-ready\"}");
#endif
}

void loop() {
#if defined(TERMINAL_LAB_OFFLINE) && !defined(TERMINAL_TEST_FAULTS)
    static int previousTouch = -1;
    const int touchLevel = digitalRead(TOUCH_SENSOR_PIN);
    if (touchLevel != previousTouch) {
        Serial.printf("{\"kind\":\"touch-level\",\"gpio\":4,\"level\":%d}\n",touchLevel);
        previousTouch = touchLevel;
    }
#endif
#ifdef TERMINAL_TEST_FAULTS
    // Test builds only. F fault target replay truth_match; S starts a scan.
    static String command;
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n') {
            int fault, target, replay, match;
            if (sscanf(command.c_str(), "F %d %d %d %d", &fault, &target, &replay, &match) == 4 && fault >= 0 && fault <= 14) {
                app.changeState(&app.idleState);
                testStream.reset(); testStream.fault = FaultStream::Fault(fault);
                testStream.target = target; testStream.replay = replay;
                testStream.replayMatch = match;
                Serial.println("{\"kind\":\"fault-armed\"}");
            } else if (command == "D") {
                Serial.printf("{\"kind\":\"uart-trace\",\"injected\":%u,\"commands\":%u,\"physical_rx_bytes\":%u,\"queue_overflow_bytes\":%u,\"gpio2_after_idle\":%d,\"original_hex\":\"",testStream.injected,testStream.commands,testStream.rxBytes,testStream.queueOverflowBytes,digitalRead(2));
                for(unsigned i=0;i<testStream.originalSize;++i) Serial.printf("%02x",testStream.original[i]);
                Serial.print("\",\"delivered_hex\":\"");
                for(unsigned i=0;i<testStream.deliveredSize;++i) Serial.printf("%02x",testStream.delivered[i]);
                Serial.println("\"}");
            } else if (command == "S") app.changeState(&app.scanningState);
            command = "";
        } else if (command.length() < 80 && c != '\r') command += c;
    }
#endif
    app.update();
}
