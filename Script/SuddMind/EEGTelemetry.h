#ifndef EEG_TELEMETRY_H
#define EEG_TELEMETRY_H

#include <Arduino.h>

#include "EEGData.h"
#include "MLManager.h"


// ==========================================
// EEG SINYAL DURUMLARI
// ==========================================

enum class EEGStatus : uint8_t {

    WAITING,       // NeuroSky bekleniyor
    NO_SIGNAL,     // Sinyal yok
    POOR_SIGNAL,   // Elektrot temasi yetersiz
    STALE,         // Veri guncel degil
    VALID          // Gecerli EEG verisi
};


// ==========================================
// GERCEK EEG TELEMETRI MODELI
// ==========================================

struct EEGTelemetry {

    // Sinyal durumu

    EEGStatus status = EEGStatus::WAITING;


    // Sekiz orijinal EEG bandi

    EEGBands bands{};


    // EEG paket bilgileri

    uint32_t bandsSequence = 0;

    uint32_t bandsTimestamp = 0;


    // NeuroSky sinyal kalitesi
    // -1 = Henuz veri alinmadi
    //  0 = Iyi sinyal

    int16_t poorSignal = -1;


    // ======================================
    // MACHINE LEARNING KALIBRASYONU
    // ======================================

    MLState calibrationState =
        MLState::IDLE;

    uint8_t calibrationCount = 0;

    uint8_t calibrationTarget =
        MLManager::CALIBRATION_EPOCHS;


    // ======================================
    // ANOMALI DURUMU
    // ======================================

    bool scoreValid = false;

    bool anomaly = false;


    // ======================================
    // ML SKORLARI
    // ======================================

    float coreMax = 0;

    float coreRms = 0;

    float globalRms = 0;


    // Sekiz bandin Z skorlari

    float z[MLManager::FEATURE_COUNT] = {};


    // ======================================
    // GECERLI EEG KONTROLU
    // ======================================

    bool hasMeasurement() const {

        return
            status == EEGStatus::VALID &&
            poorSignal == 0;
    }


    // ======================================
    // GECERLI ML SKORU KONTROLU
    // ======================================

    bool hasScore() const {

        return
            hasMeasurement() &&

            calibrationState ==
                MLState::READY &&

            calibrationCount ==
                calibrationTarget &&

            scoreValid;
    }


    // ======================================
    // GECERLI ANOMALI KONTROLU
    // ======================================

    bool hasAnomaly() const {

        return
            hasScore() &&
            anomaly;
    }
};

#endif