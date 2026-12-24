#include "MLManager.h"
#include <math.h>


// ==========================================
// ANOMALI KARARINDA KULLANILACAK BANTLAR
// ==========================================

static const uint8_t CORE_BANDS[] = {

    1,  // Theta

    2,  // Low Alpha

    3,  // High Alpha

    4   // Low Beta
};

static_assert(

    sizeof(CORE_BANDS) / sizeof(CORE_BANDS[0])
    == MLManager::CORE_COUNT,

    "Core band count mismatch"
);


// EEG bant isimleri

static const char* BAND_NAMES[] = {

    "Delta",

    "Theta",

    "Low Alpha",

    "High Alpha",

    "Low Beta",

    "High Beta",

    "Low Gamma",

    "Mid Gamma"
};


// ==========================================
// KALIBRASYON BASLAT
// ==========================================

void MLManager::startCalibration() {

    calibrated = 0;

    for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

        mean[i] = 0.0;

        m2[i] = 0.0;
    }

    resetStream();

    state = MLState::CALIBRATING;
}


// ==========================================
// ML SISTEMINI DURDUR
// ==========================================

void MLManager::stop() {

    state = MLState::IDLE;

    resetStream();
}


// ==========================================
// ANOMALI SKORLARINI GECERSIZ KIL
// ==========================================

void MLManager::invalidateScore() {

    scoreValid = false;

    streak = 0;

    coreRmsScore = 0.0f;

    coreMaxScore = 0.0f;

    globalRmsScore = 0.0f;

    for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

        z[i] = 0.0f;
    }
}


// ==========================================
// VERI AKISINI SIFIRLA
// ==========================================

void MLManager::resetStream() {

    hasLast = false;

    lastSequence = 0;

    lastEpochEnd = 0;

    invalidateScore();
}


// ==========================================
// STANDART SAPMA HESABI
// ==========================================

double MLManager::getStdLog(MLBand band) const {

    uint8_t i = static_cast<uint8_t>(band);

    if (

        i >= FEATURE_COUNT ||

        calibrated < 2

    ) {

        return NAN;
    }

    return sqrt(

        fmax(

            0.0,

            m2[i] / (calibrated - 1)
        )
    );
}


// ==========================================
// NORMALIZASYON OLCEGI
// ==========================================

double MLManager::scale(uint8_t i) const {

    double sd = getStdLog(

        static_cast<MLBand>(i)
    );

    return

        isfinite(sd) && sd > MIN_STD

        ? sd

        : MIN_STD;
}


// ==========================================
// MACHINE LEARNING UPDATE
// ==========================================

bool MLManager::update(

    const float* bandPowers,

    size_t count,

    uint32_t sequence,

    uint32_t epochEndMs

) {

    // ML aktif degilse veri isleme

    if (state == MLState::IDLE) {

        return false;
    }


    // ======================================
    // 1. EPOK DOGRULAMA
    // ======================================

    if (hasLast) {

        uint32_t step =
            sequence - lastSequence;


        // Tekrarlanan veya eski epoklar

        if (

            step == 0 ||

            step >= 0x80000000UL

        ) {

            return false;
        }


        uint32_t gap =
            epochEndMs - lastEpochEnd;


        // Gecersiz zaman bilgisi

        if (

            gap == 0 ||

            gap >= 0x80000000UL

        ) {

            invalidateScore();

            return false;
        }


        // Veri kesintisi kontrolu

        if (

            step > 1 ||

            gap > MAX_GAP_MS

        ) {

            invalidateScore();
        }
    }


    // ======================================
    // 2. VERI DOGRULAMA
    // ======================================

    if (

        bandPowers == nullptr ||

        count != FEATURE_COUNT

    ) {

        invalidateScore();

        return false;
    }

    double x[FEATURE_COUNT];

    bool anyPositive = false;


    for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

        float p = bandPowers[i];


        // Gecersiz sayilari reddet

        if (

            !isfinite(p) ||

            p < 0.0f

        ) {

            invalidateScore();

            return false;
        }

        if (p > 0.0f) {

            anyPositive = true;
        }


        // Logaritmik donusum

        x[i] = log10(

            1.0 + static_cast<double>(p)
        );
    }


    // Butun bantlar sifirsa reddet

    if (!anyPositive) {

        invalidateScore();

        return false;
    }


    hasLast = true;

    lastSequence = sequence;

    lastEpochEnd = epochEndMs;


    // ======================================
    // 3. WELFORD ONLINE LEARNING
    // ======================================

    if (state == MLState::CALIBRATING) {

        calibrated++;

        for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

            double delta =
                x[i] - mean[i];

            mean[i] +=
                delta / calibrated;

            m2[i] +=

                delta * (x[i] - mean[i]);
        }


        // 18 gecerli epok tamamlandi

        if (calibrated >= CALIBRATION_EPOCHS) {

            state = MLState::READY;
        }

        return true;
    }


    // ======================================
    // 4. SEKIZ BANTLIK Z-SCORE
    // ======================================

    double sumAll = 0.0;

    for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

        z[i] =

            (x[i] - mean[i])

            / scale(i);

        sumAll +=

            double(z[i]) * z[i];
    }


    // ======================================
    // 5. GLOBAL RMS
    // ======================================

    globalRmsScore = sqrt(

        sumAll / FEATURE_COUNT
    );


    // ======================================
    // 6. CORE RMS VE CORE MAX
    // ======================================

    double sumCore = 0.0;

    coreMaxScore = 0.0f;

    for (uint8_t i = 0; i < CORE_COUNT; i++) {

        float v = z[CORE_BANDS[i]];

        sumCore +=

            double(v) * v;

        float mag = fabsf(v);

        if (mag > coreMaxScore) {

            coreMaxScore = mag;
        }
    }

    coreRmsScore = sqrt(

        sumCore / CORE_COUNT
    );

    scoreValid = true;


    // ======================================
    // 7. ANOMALI KARAR MEKANIZMASI
    // ======================================

    if (coreMaxScore >= CORE_THRESHOLD) {

        if (streak < REQUIRED_STREAK) {

            streak++;
        }

    } else {

        streak = 0;
    }

    return true;
}


// ==========================================
// ESKIMIS VERI KONTROLU
// ==========================================

void MLManager::tick(uint32_t now) {

    if (

        hasLast &&

        now - lastEpochEnd > MAX_GAP_MS

    ) {

        invalidateScore();
    }
}


// ==========================================
// MODEL DURUMU
// ==========================================

MLState MLManager::getState() const {

    return state;
}


uint8_t MLManager::getCalibrationCount() const {

    return calibrated;
}


bool MLManager::hasScore() const {

    return scoreValid;
}


bool MLManager::isAnomaly() const {

    return

        state == MLState::READY &&

        scoreValid &&

        streak >= REQUIRED_STREAK;
}


// ==========================================
// SKORLARI DISARI AKTAR
// ==========================================

float MLManager::getCoreRmsScore() const {

    return scoreValid ? coreRmsScore : NAN;
}


float MLManager::getCoreMaxScore() const {

    return scoreValid ? coreMaxScore : NAN;
}


float MLManager::getGlobalRmsScore() const {

    return scoreValid ? globalRmsScore : NAN;
}


// ==========================================
// BANDA OZEL ISTATISTIKLER
// ==========================================

float MLManager::getBandZ(MLBand band) const {

    uint8_t i = static_cast<uint8_t>(band);

    return

        scoreValid && i < FEATURE_COUNT

        ? z[i]

        : NAN;
}


double MLManager::getMeanLog(MLBand band) const {

    uint8_t i = static_cast<uint8_t>(band);

    return

        calibrated > 0 && i < FEATURE_COUNT

        ? mean[i]

        : NAN;
}


// ==========================================
// ML DURUM RAPORU
// ==========================================

void MLManager::printStatus() const {

    Serial.println("========================");

    Serial.println("ML MANAGER");

    Serial.print("State: ");

    switch (state) {

        case MLState::IDLE:

            Serial.println("IDLE");

            break;

        case MLState::CALIBRATING:

            Serial.println("CALIBRATING");

            break;

        case MLState::READY:

            Serial.println("READY");

            break;
    }


    // Kalibrasyon ilerlemesi

    Serial.print("Calibration: ");

    Serial.print(
        (unsigned long)calibrated
    );

    Serial.print("/");

    Serial.println(
        (unsigned long)CALIBRATION_EPOCHS
    );


    // Kisisel EEG modeli

    if (state == MLState::READY) {

        for (uint8_t i = 0; i < FEATURE_COUNT; i++) {

            Serial.print(BAND_NAMES[i]);

            Serial.print(" | Mean: ");

            Serial.print(mean[i], 4);

            Serial.print(" | Std: ");

            Serial.print(

                getStdLog(static_cast<MLBand>(i)),

                4
            );

            Serial.print(" | Z: ");

            if (scoreValid) {

                Serial.println(z[i], 4);

            } else {

                Serial.println("N/A");
            }
        }
    }


    // Anomali skorlari

    if (scoreValid) {

        Serial.print("Global RMS: ");

        Serial.println(globalRmsScore, 4);

        Serial.print("Core RMS: ");

        Serial.println(coreRmsScore, 4);

        Serial.print("Core Max: ");

        Serial.println(coreMaxScore, 4);

    } else {

        Serial.println("Scores: N/A");
    }


    Serial.print("Threshold: ");

    Serial.println(CORE_THRESHOLD, 2);

    Serial.print("Streak: ");

    Serial.println((unsigned long)streak);

    Serial.print("Anomaly: ");

    Serial.println(

        isAnomaly() ? "YES" : "NO"
    );

    Serial.println("========================");
}


// ==========================================
// ML MANAGER SELF TEST
// ==========================================

void MLManager::runSelfTest() {

    MLManager test;

    bool ok = true;

    Serial.println("ML MANAGER SELF TEST");


    auto check = [&](const char* name, bool pass) {

        Serial.print(name);

        Serial.println(

            pass ? ": PASS" : ": FAIL"
        );

        ok = ok && pass;
    };


    // Sentetik test band gucleri

    float baseline[FEATURE_COUNT] = {

        99,

        999,

        9999,

        999,

        9999,

        99,

        999,

        999
    };


    // TEST 1: Pasif model veri kabul etmemeli

    check(

        "Idle rejection",

        !test.update(baseline, 8, 1, 10000)
    );


    // TEST 2: Tekrarlanan veri reddi

    test.startCalibration();

    bool first = test.update(

        baseline, 8, 1, 10000
    );

    bool duplicate = !test.update(

        baseline, 8, 1, 10000
    );

    check(

        "Duplicate rejection",

        first &&

        duplicate &&

        test.calibrated == 1
    );


    // TEST 3: Gecersiz bant reddi

    float invalid[FEATURE_COUNT] = {

        99, NAN, 99, 99, 99, 99, 99, 99
    };

    float zero[FEATURE_COUNT] = {};

    check(

        "Invalid band rejection",

        !test.update(invalid, 8, 2, 20000) &&

        !test.update(zero, 8, 2, 20000) &&

        !test.update(baseline, 7, 2, 20000) &&

        test.calibrated == 1
    );


    // TEST 4: Sekiz bantlik kalibrasyon

    for (uint32_t i = 2; i <= 18; i++) {

        test.update(

            baseline,

            8,

            i,

            i * 10000
        );
    }

    check(

        "Eight band calibration",

        test.state == MLState::READY &&

        test.calibrated == 18 &&

        fabs(

            test.getMeanLog(MLBand::THETA) - 3.0

        ) < 0.00001 &&

        fabs(

            test.getMeanLog(MLBand::MID_GAMMA) - 3.0

        ) < 0.00001 &&

        !test.hasScore()
    );


    // TEST 5: Normal veri

    test.update(

        baseline, 8, 19, 190000
    );

    check(

        "Normal score",

        test.hasScore() &&

        test.getCoreMaxScore() < 0.0001 &&

        test.getGlobalRmsScore() < 0.0001 &&

        !test.isAnomaly()
    );


    // TEST 6: Ana karar disindaki bantlar

    float gammaOnly[FEATURE_COUNT] = {

        99, 999, 9999, 999,

        9999, 99, 999, 9999
    };

    test.update(

        gammaOnly, 8, 20, 200000
    );

    check(

        "Non-core band separation",

        test.getGlobalRmsScore() > 7.0 &&

        test.getCoreMaxScore() < 0.0001 &&

        !test.isAnomaly()
    );


    // TEST 7: Core Max ve RMS hesabi

    float high[FEATURE_COUNT] = {

        99, 999, 9999, 999,

        9999, 99, 999, 999
    };

    high[1] = pow(10.0, 3.2) - 1.0;

    test.update(

        high, 8, 21, 210000
    );

    check(

        "Core max and RMS",

        fabs(test.getCoreMaxScore() - 4.0) < 0.001 &&

        fabs(test.getCoreRmsScore() - 2.0) < 0.001 &&

        fabs(

            test.getGlobalRmsScore() - sqrt(2.0)

        ) < 0.001 &&

        !test.isAnomaly()
    );


    // TEST 8: Ardisik iki anomali

    test.update(

        high, 8, 22, 220000
    );

    check(

        "Two consecutive anomalies",

        test.isAnomaly()
    );


    // TEST 9: Eskimis skor reddi

    test.tick(236000);

    check(

        "Stale score rejection",

        !test.hasScore() &&

        !test.isAnomaly()
    );


    // TEST 10: Veri kesintisi

    test.update(

        high, 8, 24, 240000
    );

    check(

        "Gap resets streak",

        !test.isAnomaly()
    );


    // TEST 11: Yeniden ardisik anomali

    test.update(

        high, 8, 25, 250000
    );

    check(

        "New consecutive anomaly",

        test.isAnomaly()
    );


    // TEST 12: Normal duruma donus

    test.update(

        baseline, 8, 26, 260000
    );

    check(

        "Recovery",

        !test.isAnomaly()
    );


    // TEST 13: Akis sifirlama

    test.resetStream();

    check(

        "Stream reset preserves baseline",

        test.state == MLState::READY &&

        test.calibrated == 18 &&

        !test.hasScore() &&

        test.update(baseline, 8, 1, 10000)
    );


    // TEST 14: Logaritmik Welford varyansi

    test.startCalibration();

    for (uint32_t i = 1; i <= 18; i++) {

        float powers[FEATURE_COUNT];

        for (uint8_t j = 0; j < FEATURE_COUNT; j++) {

            powers[j] =

                (i % 2 == 0)

                ? 999.0f

                : 9.0f;
        }

        test.update(

            powers,

            8,

            i,

            i * 10000
        );
    }

    check(

        "Log Welford variance",

        fabs(

            test.getMeanLog(MLBand::DELTA) - 2.0

        ) < 0.00001 &&

        fabs(

            test.getStdLog(MLBand::DELTA)

            - sqrt(18.0 / 17.0)

        ) < 0.00001
    );


    // TEST 15: Modeli durdurma

    test.stop();

    check(

        "Stop",

        test.state == MLState::IDLE &&

        !test.hasScore() &&

        !test.update(baseline, 8, 19, 190000)
    );


    // SONUC

    Serial.println(

        ok

        ? "ML SELF TEST: PASS"

        : "ML SELF TEST: FAIL"
    );
}