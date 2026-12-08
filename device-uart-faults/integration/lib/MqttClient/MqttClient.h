#pragma once
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <map>

class MqttClient {
public:
    // Generic callback that passes the JSON payload for flexibility
    typedef std::function<void(JsonVariant payload)> CommandCallback;

    MqttClient(const char* ssid, const char* pass, const char* server, int port, const char* deviceId, const char* mqttUser, const char* mqttPass);
    
    void connectWiFi();
    void setup();
    void loop();
    
    // Register handlers for different "mode" values
    void registerHandler(const char* mode, CommandCallback callback);
    
    // Replace the old HTTP sendAttendance with an MQTT publish
    bool publishEvent(const char* subTopic, JsonDocument& doc);

private:
    const char* _ssid;
    const char* _pass;
    const char* _server;
    int _port;
    const char* _deviceId;
    const char* _mqttUser;
    const char* _mqttPass;

    WiFiClient _espClient;
    PubSubClient _client;
    String _commandTopic;
    std::map<String, CommandCallback> _handlers;

    void reconnect();
    void callback(char* topic, byte* payload, unsigned int length);
};
