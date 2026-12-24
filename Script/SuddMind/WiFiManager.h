#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>

class WiFiManager {

private:

    bool connected = false;

    unsigned long lastAttempt = 0;

    const unsigned long retryInterval = 15000;

public:

    void begin(
        const char* ssid,
        const char* password
    );

    bool update();

    bool isConnected() const;

    IPAddress getLocalIP() const;
};

#endif