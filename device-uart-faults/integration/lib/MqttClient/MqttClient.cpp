#include "MqttClient.h"

MqttClient::MqttClient(const char* ssid, const char* pass, const char* server, int port, const char* deviceId, const char* mqttUser, const char* mqttPass)
    : _ssid(ssid), _pass(pass), _server(server), _port(port), _deviceId(deviceId), _mqttUser(mqttUser), _mqttPass(mqttPass), _client(_espClient) {
    _commandTopic = "cmd/" + String(_deviceId) + "/service";
}

void MqttClient::connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(_ssid, _pass);

    Serial.print("[WiFi] Connecting");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\n[WiFi] Connected: %s\n", WiFi.localIP().toString().c_str());
}

void MqttClient::setup() {
    _client.setServer(_server, _port);
    
    // Using a lambda to bridge the PubSubClient callback to our class method
    _client.setCallback([this](char* topic, byte* payload, unsigned int length) {
        this->callback(topic, payload, length);
    });
}

void MqttClient::loop() {
    if (!_client.connected()) {
        reconnect();
    }
    _client.loop();
}

void MqttClient::registerHandler(const char* mode, CommandCallback callback) {
    _handlers[String(mode)] = callback;
}

void MqttClient::callback(char* topic, byte* payload, unsigned int length) {
    Serial.printf("[MQTT] Message arrived on topic: %s\n", topic);

    Serial.print("[MQTT] Raw Payload: ");
    for (unsigned int i = 0; i < length; i++) {
        Serial.print((char)payload[i]);
    }
    Serial.println();

    StaticJsonDocument<512> doc;
    DeserializationError error = deserializeJson(doc, payload, length);

    if (error) {
        Serial.print(F("[MQTT] deserializeJson() failed: "));
        Serial.println(error.f_str());
        return;
    }

    // Enforce NestJS structure: payload inside "data"
    JsonVariant command = doc["data"];

    const char* mode = command["mode"];
    if (mode && _handlers.count(String(mode))) {
        _handlers[String(mode)](command);
    } else {
        Serial.printf("[MQTT] No handler registered for mode: %s\n", mode ? mode : "NULL");
    }
}

bool MqttClient::publishEvent(const char* subTopic, JsonDocument& doc) {
    if (!_client.connected()) return false;

    String topic = "events/" + String(_deviceId) + "/" + String(subTopic);
    String payload;
    serializeJson(doc, payload);

    Serial.printf("[MQTT] Publishing to %s: %s\n", topic.c_str(), payload.c_str());
    return _client.publish(topic.c_str(), payload.c_str());
}

void MqttClient::reconnect() {
    while (!_client.connected()) {
        Serial.print("[MQTT] Attempting connection...");
        if (_client.connect(_deviceId, _mqttUser, _mqttPass)) {
            Serial.println("connected");
            _client.subscribe(_commandTopic.c_str());
            Serial.printf("[MQTT] Subscribed to: %s\n", _commandTopic.c_str());
        } else {
            Serial.print("failed, rc=");
            Serial.print(_client.state());
            Serial.println(" try again in 5 seconds");
            delay(5000);
        }
    }
}
