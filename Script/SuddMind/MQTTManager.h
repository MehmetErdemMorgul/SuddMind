#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <ESP_SSLClient.h>
#include <PubSubClient.h>

#include "EEGTelemetry.h"


// ==========================================
// SUDDMIND MQTT MANAGER
// ==========================================

class MQTTManager {

private:

    // TCP baglantisi

    WiFiClient wifiClient;


    // Optimize edilmis BearSSL baglantisi

    ESP_SSLClient secureClient;


    // MQTT istemcisi

    PubSubClient client;


    // ======================================
    // MQTT KIMLIKLERI
    // ======================================

    char clientId[40] = {};

    char topic[80] = {};

    char feedbackTopic[80] = {};
    char feedbackSession[17] = {};
    char feedbackText[166] = {};
    int feedbackCount = -1;
    bool feedbackChanged = false;
    bool subscribeSent = false;
    unsigned long lastSubscribe = 0;
    void subscribeFeedback();
    void receiveFeedback(const char* name, const uint8_t* bytes, unsigned int length);


    // ======================================
    // ZAMANLAYICILAR
    // ======================================

    unsigned long lastAttempt = 0;

    unsigned long sequence = 0;


    // ======================================
    // BAGLANTI DURUMLARI
    // ======================================

    bool attempted = false;

    bool clockStarted = false;

    bool initialized = false;


    // ======================================
    // YARDIMCI FONKSIYONLAR
    // ======================================

    bool clockReady();

    void printMemory();

    void printError(int errorCode);

    const char* getEEGStatusName(
        EEGStatus status
    );

    const char* getCalibrationStateName(
        MLState state
    );


public:

    MQTTManager();
    void setFeedbackContext(const char* id, int count);
    bool takeFeedbackChange();
    const char* feedbackFor(const char* id, int count) const;


    // MQTT baslatma

    void begin();


    // MQTT baglanti yonetimi

    void update(
        bool wifiConnected
    );


    // MQTT baglanti kontrolu

    bool isConnected();


    // Gercek EEG ve ML telemetrisi

    bool publishData(

        const EEGTelemetry& eeg,

        const char* state,

        const char* sessionId,

        unsigned long duration,

        int warningCount
    );
};

#endif