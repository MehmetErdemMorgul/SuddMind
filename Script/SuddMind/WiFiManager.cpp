#include "WiFiManager.h"

void WiFiManager::begin(
    const char* ssid,
    const char* password
) {

    // Baglanti hatalarini takip et
    WiFi.onEvent(
        [](WiFiEvent_t event, WiFiEventInfo_t info) {

            Serial.print("WiFi hata kodu: ");

            Serial.println(
                info.wifi_sta_disconnected.reason
            );
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED
    );

    WiFi.mode(WIFI_STA);

    WiFi.setAutoReconnect(false);

    Serial.println("WiFi baglantisi baslatiliyor...");

    Serial.print("Hedef ag: ");
    Serial.println(ssid);

    WiFi.begin(ssid, password);

    lastAttempt = millis();
}

bool WiFiManager::update() {

    bool currentStatus =
        WiFi.status() == WL_CONNECTED;

    bool changed = currentStatus != connected;

    if (changed) {

        connected = currentStatus;

        if (connected) {

            Serial.println("WiFi baglandi!");

            Serial.print("IP adresi: ");
            Serial.println(WiFi.localIP());

            Serial.print("RSSI: ");
            Serial.println(WiFi.RSSI());
        }

        else {

            Serial.println("WiFi baglantisi kesildi!");

            lastAttempt = millis();
        }
    }

    if (!connected &&
        millis() - lastAttempt >= retryInterval) {

        Serial.print("WiFi durum kodu: ");
        Serial.println(WiFi.status());

        Serial.println("WiFi yeniden deneniyor...");

        lastAttempt = millis();

        WiFi.reconnect();
    }

    return changed;
}

bool WiFiManager::isConnected() const {

    return connected;
}

IPAddress WiFiManager::getLocalIP() const {

    return WiFi.localIP();
}