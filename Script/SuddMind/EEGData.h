#ifndef EEG_DATA_H
#define EEG_DATA_H

#include <Arduino.h>


// SEKIZ ORIJINAL EEG BANDI

struct EEGBands {

    uint32_t delta = 0;
    uint32_t theta = 0;

    uint32_t lowAlpha = 0;
    uint32_t highAlpha = 0;

    uint32_t lowBeta = 0;
    uint32_t highBeta = 0;

    uint32_t lowGamma = 0;
    uint32_t midGamma = 0;
};


// EEG VERI MODELI

struct EEGData {

    EEGBands bands;

    uint8_t poorSignal = 200;

    uint8_t attention = 0;
    uint8_t meditation = 0;

    int16_t rawEEG = 0;


    // VERI GECERLILIK KONTROLLERI

    bool hasBands = false;
    bool hasSignalQuality = false;

    bool hasAttention = false;
    bool hasMeditation = false;

    bool hasRaw = false;


    // VERININ ALINDIGI ZAMANLAR

    uint32_t bandsTimestamp = 0;
    uint32_t signalTimestamp = 0;

    uint32_t attentionTimestamp = 0;
    uint32_t meditationTimestamp = 0;

    uint32_t rawTimestamp = 0;


    // ORNEK SAYACLARI

    uint32_t bandsSequence = 0;
    uint32_t rawSequence = 0;
};

#endif