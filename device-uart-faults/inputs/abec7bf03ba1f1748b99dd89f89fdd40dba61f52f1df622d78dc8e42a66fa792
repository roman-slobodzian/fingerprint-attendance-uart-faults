#include "ApiClient.h"

// MOVE INCLUDES HERE (Clean .h)
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

// --- SANITY CHECK ---
#ifndef API_HOST
    #error "API_HOST is not defined! Please check platformio.ini"
#endif

ApiClient::ApiClient(const char* ssid, const char* pass, const char* apiKey, const char* rootCA) {
    _ssid = ssid;
    _password = pass;
    _apiKey = apiKey;
    _rootCA = rootCA;
}

void ApiClient::connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(_ssid, _password);

    Serial.print("[WiFi] Connecting");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\n[WiFi] Connected: %s\n", WiFi.localIP().toString().c_str());
}

String ApiClient::getBaseUrl() {
    // 1. Determine Protocol
    String protocol = (USE_SSL) ? "https://" : "http://";

    // 2. Determine Port Suffix (Hide if standard 80/443)
    String port = "";
    if (API_PORT != 80 && API_PORT != 443) {
        port = ":" + String(API_PORT);
    }

    // 3. Combine: https:// + my-api.com + :3000
    return protocol + String(API_HOST) + port;
}

bool ApiClient::sendAttendance(int fingerprintId, String deviceId, String isoTime) {
    HTTPClient http;
    String url = getBaseUrl() + "/api/attendance";

    Serial.printf("[API] Sending to: %s\n", url.c_str());

    // --- CONNECTION LOGIC ---
    // We use the macro USE_SSL directly here
    bool connectionSuccess = false;

    if (USE_SSL) {
        WiFiClientSecure client;
        client.setCACert(_rootCA);
        connectionSuccess = http.begin(client, url);
    } else {
        WiFiClient client;
        connectionSuccess = http.begin(client, url);
    }

    // ... Rest of the function remains exactly the same ...
    if (!connectionSuccess) return false;

    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-device-secret", _apiKey);

    StaticJsonDocument<256> doc;
    doc["fingerprintId"] = fingerprintId;
    doc["deviceId"] = deviceId;
    doc["timestamp"] = isoTime;

    String requestBody;
    serializeJson(doc, requestBody);

    int httpCode = http.POST(requestBody);
    http.end();

    return (httpCode == 200 || httpCode == 201);
}