#ifndef FEATURE_EXTRACTOR_H
#define FEATURE_EXTRACTOR_H

#include <Arduino.h>
#include "EEGData.h"


// ML MODEL GIRDI INDEKSLERI

enum MLFeatureIndex {

    ML_THETA = 0,
    ML_LOW_ALPHA,
    ML_HIGH_ALPHA,
    ML_LOW_BETA,

    ML_FEATURE_COUNT
};


// ISLENMIS EEG EPOKU

struct EEGFeatures {

    // Orijinal bant ortalamalari

    float delta = 0;
    float theta = 0;

    float lowAlpha = 0;
    float highAlpha = 0;

    float lowBeta = 0;
    float highBeta = 0;

    float lowGamma = 0;
    float midGamma = 0;


    // Birlesik bantlar

    float alpha = 0;
    float beta = 0;
    float gamma = 0;


    // Matematiksel oranlar

    float thetaBeta = 0;
    float thetaAlpha = 0;
    float engagementIndex = 0;


    // ML icin logaritmik ozellikler

    float mlValues[ML_FEATURE_COUNT] = {};


    // Epok bilgileri

    uint32_t sampleCount = 0;

    uint32_t windowStartMs = 0;
    uint32_t windowEndMs = 0;

    uint32_t sequence = 0;
};


// FEATURE EXTRACTOR

class FeatureExtractor {

private:

    static constexpr uint32_t EPOCH_MS = 10000;

    static constexpr uint32_t MIN_SAMPLES = 8;

    static constexpr uint32_t MIN_GAP_MS = 500;

    static constexpr uint32_t MAX_GAP_MS = 2500;


    double sums[8] = {};

    uint32_t sampleCount = 0;

    uint32_t windowStart = 0;

    uint32_t lastTimestamp = 0;

    uint32_t lastSeenSequence = 0;

    uint32_t epochSequence = 0;

    uint32_t lastConnectionEpoch = 0;

    uint32_t lastDroppedBytes = 0;


    EEGFeatures latest;

    bool latestValid = false;


    void clearWindow();

    void invalidate();

    void addSample(const EEGData& data);

    bool buildEpoch();


public:

    bool update(

        const EEGData& data,

        bool connected,

        uint32_t connectionEpoch,

        uint32_t droppedBytes,

        uint32_t now
    );

    const EEGFeatures& getFeatures() const;

    bool hasFeatures() const;

    void reset();

    void printStatus() const;

    static void runSelfTest();
};

#endif