#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "BluetoothManager.h"
#include "EEGTelemetry.h"

enum class Screen : uint8_t {
    HOME,
    EEG_WAITING,
    SIGNAL_WARNING,
    CALIBRATION,
    CALIBRATION_COMPLETE,
    SESSION,
    WARNING,
    REPORT
};

struct DisplayData {
    unsigned long duration = 0;
    int warningCount = 0;

    bool wifiConnected = false;
    bool mqttConnected = false;
    BluetoothState bluetoothState = BluetoothState::OFF;

    EEGStatus eegStatus = EEGStatus::WAITING;
    int16_t poorSignal = -1;
    float thetaBeta = 0;
    bool thetaBetaValid = false;

    MLState calibrationState = MLState::IDLE;
    uint8_t calibrationCount = 0;
    uint8_t calibrationTarget = MLManager::CALIBRATION_EPOCHS;

    bool scoreValid = false;
    bool anomaly = false;
    float anomalyScore = 0;
    float coreRms = 0;
    float globalRms = 0;
    float threshold = MLManager::CORE_THRESHOLD;

    const char* feedbackText = nullptr;
    bool aiFeedbackAvailable = false;
};

class DisplayManager {
public:
    DisplayManager();
    void begin();
    void render(Screen screen, const DisplayData& data);
    void updateConnectionIcons(bool wifi, BluetoothState bt, bool mqtt = false);

private:
    Adafruit_ST7735 tft;
    bool wifiConnected_ = false;
    bool mqttConnected_ = false;
    BluetoothState bluetoothState_ = BluetoothState::OFF;

    void drawHeader();
    void drawWiFiIcon();
    void drawBluetoothIcon();
    void drawMQTTIcon();
    void printDuration(unsigned long ms);
    void drawProgressBar(int x, int y, int w, int h, float value, uint16_t color);
    void drawCenteredText(const char* text, int y, uint8_t size, uint16_t color);
    void drawWrappedText(const char* text, int x, int y, int width, int limit, uint16_t color);

    void drawHome(const DisplayData& data);
    void drawEEGWaiting(const DisplayData& data);
    void drawSignalWarning(const DisplayData& data);
    void drawCalibration(const DisplayData& data);
    void drawCalibrationComplete(const DisplayData& data);
    void drawSession(const DisplayData& data);
    void drawWarning(const DisplayData& data);
    void drawReport(const DisplayData& data);
};
