#ifndef ML_MANAGER_H
#define ML_MANAGER_H

#include <Arduino.h>


// ==========================================
// MACHINE LEARNING DURUMLARI
// ==========================================

enum class MLState : uint8_t {

    IDLE,

    CALIBRATING,

    READY
};


// ==========================================
// EEG BANT SIRALAMASI
// ==========================================

enum class MLBand : uint8_t {

    DELTA = 0,

    THETA = 1,

    LOW_ALPHA = 2,

    HIGH_ALPHA = 3,

    LOW_BETA = 4,

    HIGH_BETA = 5,

    LOW_GAMMA = 6,

    MID_GAMMA = 7
};


// ==========================================
// MACHINE LEARNING MANAGER
// ==========================================

class MLManager {

public:

    // Temel algoritma parametreleri

    static constexpr uint8_t FEATURE_COUNT = 8;

    static constexpr uint8_t CORE_COUNT = 4;

    static constexpr uint8_t CALIBRATION_EPOCHS = 18;

    static constexpr float CORE_THRESHOLD = 2.87f;


    // Model yonetimi

    void startCalibration();

    void stop();

    void resetStream();

    void invalidateScore();


    // Yeni EEG epokunu isle

    bool update(

        const float* bandPowers,

        size_t count,

        uint32_t sequence,

        uint32_t epochEndMs
    );


    // Eski veri kontrolu

    void tick(uint32_t now);


    // Model durumu

    MLState getState() const;

    uint8_t getCalibrationCount() const;

    bool hasScore() const;

    bool isAnomaly() const;


    // Anomali skorlari

    float getCoreRmsScore() const;

    float getCoreMaxScore() const;

    float getGlobalRmsScore() const;


    // Banda ozel istatistikler

    float getBandZ(MLBand band) const;

    double getMeanLog(MLBand band) const;

    double getStdLog(MLBand band) const;


    // Test ve hata ayiklama

    void printStatus() const;

    static void runSelfTest();


private:

    // Sayisal kararlilik

    static constexpr double MIN_STD = 0.05;


    // Ardisik epok kontrolu

    static constexpr uint8_t REQUIRED_STREAK = 2;

    static constexpr uint32_t MAX_GAP_MS = 15000;


    // Model durumu

    MLState state = MLState::IDLE;


    // Sekiz bant icin Welford istatistikleri

    double mean[FEATURE_COUNT] = {};

    double m2[FEATURE_COUNT] = {};


    // Sekiz bant icin Z-score

    float z[FEATURE_COUNT] = {};


    // Kalibrasyon bilgileri

    uint8_t calibrated = 0;

    uint8_t streak = 0;


    // Epok kontrolu

    bool hasLast = false;

    uint32_t lastSequence = 0;

    uint32_t lastEpochEnd = 0;


    // Skor gecerliligi

    bool scoreValid = false;


    // Hesaplanan skorlar

    float coreRmsScore = 0.0f;

    float coreMaxScore = 0.0f;

    float globalRmsScore = 0.0f;


    // Normalizasyon olcegi

    double scale(uint8_t index) const;
};

#endif