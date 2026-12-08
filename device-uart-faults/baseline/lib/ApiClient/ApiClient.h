#ifndef API_CLIENT_H
#define API_CLIENT_H

#include <Arduino.h>

class ApiClient {
private:
    const char* _ssid;
    const char* _password;
    const char* _apiKey;     // x-device-secret
    const char* _rootCA;     // Only used in Production

    // Internal helper to get the configured host based on Env
    String getBaseUrl();

public:
    ApiClient(const char* ssid, const char* pass, const char* apiKey, const char* rootCA);

    // Connects to WiFi (Blocking)
    void connectWiFi();

    // Sends attendance data
    // Returns true if server responds with 200/201
    bool sendAttendance(int fingerprintId, String deviceId, String isoTime);
};

#endif
