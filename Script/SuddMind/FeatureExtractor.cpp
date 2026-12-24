#include "FeatureExtractor.h"

#include <math.h>


// EPOK TAMPONUNU TEMIZLE

void FeatureExtractor::clearWindow() {

    for (int i = 0; i < 8; i++) {

        sums[i] = 0;
    }

    sampleCount = 0;

    windowStart = 0;
    lastTimestamp = 0;
}


// GECERSIZ VERI DURUMU

void FeatureExtractor::invalidate() {

    clearWindow();

    latestValid = false;
}


// SISTEMI SIFIRLA

void FeatureExtractor::reset() {

    invalidate();

    latest = EEGFeatures{};

    lastSeenSequence = 0;

    epochSequence = 0;
}


// YENI EEG ORNEGINI EKLE

void FeatureExtractor::addSample(
    const EEGData& data
) {

    if (sampleCount == 0) {

        windowStart = data.bandsTimestamp;
    }


    // Bant degerlerini biriktir

    sums[0] += data.bands.delta;
    sums[1] += data.bands.theta;

    sums[2] += data.bands.lowAlpha;
    sums[3] += data.bands.highAlpha;

    sums[4] += data.bands.lowBeta;
    sums[5] += data.bands.highBeta;

    sums[6] += data.bands.lowGamma;
    sums[7] += data.bands.midGamma;


    sampleCount++;

    lastTimestamp = data.bandsTimestamp;
}


// 10 SANIYELIK EPOKU OLUSTUR

bool FeatureExtractor::buildEpoch() {

    if (sampleCount < MIN_SAMPLES) {

        latestValid = false;

        return false;
    }

    EEGFeatures result;


    // BANT ORTALAMALARI

    result.delta = sums[0] / sampleCount;

    result.theta = sums[1] / sampleCount;

    result.lowAlpha = sums[2] / sampleCount;

    result.highAlpha = sums[3] / sampleCount;

    result.lowBeta = sums[4] / sampleCount;

    result.highBeta = sums[5] / sampleCount;

    result.lowGamma = sums[6] / sampleCount;

    result.midGamma = sums[7] / sampleCount;


    // BIRLESIK BANTLAR

    result.alpha =

        result.lowAlpha +
        result.highAlpha;

    result.beta =

        result.lowBeta +
        result.highBeta;

    result.gamma =

        result.lowGamma +
        result.midGamma;


    // SIFIRA BOLUNME KONTROLU

    if (

        result.alpha <= 0 ||

        result.beta <= 0

    ) {

        latestValid = false;

        return false;
    }


    // THETA / BETA RATIO

    result.thetaBeta =

        result.theta /
        result.beta;


    // THETA / ALPHA RATIO

    result.thetaAlpha =

        result.theta /
        result.alpha;


    // ENGAGEMENT INDEX

    result.engagementIndex =

        result.beta /
        (result.alpha + result.theta);


    // LOGARITMIK ML OZELLIKLERI

    result.mlValues[ML_THETA] =

        log10f(result.theta + 1.0f);


    result.mlValues[ML_LOW_ALPHA] =

        log10f(result.lowAlpha + 1.0f);


    result.mlValues[ML_HIGH_ALPHA] =

        log10f(result.highAlpha + 1.0f);


    result.mlValues[ML_LOW_BETA] =

        log10f(result.lowBeta + 1.0f);


    // EPOK METADATA

    result.sampleCount = sampleCount;

    result.windowStartMs = windowStart;

    result.windowEndMs =

        windowStart + EPOCH_MS;

    result.sequence = ++epochSequence;


    latest = result;

    latestValid = true;

    return true;
}


// GERCEK ZAMANLI FEATURE EXTRACTION

bool FeatureExtractor::update(

    const EEGData& data,

    bool connected,

    uint32_t connectionEpoch,

    uint32_t droppedBytes,

    uint32_t now

) {

    // 1. BAGLANTI DEGISIKLIGI

    if (

        connectionEpoch != lastConnectionEpoch ||

        droppedBytes != lastDroppedBytes

    ) {

        lastConnectionEpoch = connectionEpoch;

        lastDroppedBytes = droppedBytes;

        invalidate();

        lastSeenSequence = 0;
    }


    // 2. BAGLANTI VE VERI KONTROLU

    if (!connected || !data.hasBands) {

        invalidate();

        lastSeenSequence = 0;

        return false;
    }


    // 3. SINYAL KALITESI

    bool signalValid =

        data.hasSignalQuality &&

        data.poorSignal == 0 &&

        (now - data.signalTimestamp <= 2500);


    bool bandsFresh =

        (now - data.bandsTimestamp <= 2500);


    int32_t timestampDifference =

        static_cast<int32_t>(

            data.bandsTimestamp -

            data.signalTimestamp
        );


    bool timestampsValid =

        timestampDifference >= -2000 &&

        timestampDifference <= 2000;


    if (

        !signalValid ||

        !bandsFresh ||

        !timestampsValid

    ) {

        invalidate();

        lastSeenSequence =

            data.bandsSequence;

        return false;
    }


    // 4. AYNI PAKETI TEKRAR ISLEME

    if (

        data.bandsSequence ==

        lastSeenSequence

    ) {

        return false;
    }


    // 5. PAKET ATLAMA KONTROLU

    if (

        lastSeenSequence != 0 &&

        data.bandsSequence !=
        lastSeenSequence + 1

    ) {

        invalidate();
    }

    lastSeenSequence =

        data.bandsSequence;


    // 6. ML BANT GECERLILIGI

    if (

        data.bands.theta == 0 ||

        data.bands.lowAlpha == 0 ||

        data.bands.highAlpha == 0 ||

        data.bands.lowBeta == 0

    ) {

        invalidate();

        return false;
    }


    // 7. ORNEKLER ARASI ZAMAN

    if (sampleCount > 0) {

        uint32_t gap =

            data.bandsTimestamp -
            lastTimestamp;

        if (

            gap > MAX_GAP_MS ||

            gap < MIN_GAP_MS

        ) {

            invalidate();
        }
    }


    // 8. EPOK TAMAMLANDI MI?

    bool epochCompleted = false;

    if (

        sampleCount > 0 &&

        data.bandsTimestamp -
        windowStart >= EPOCH_MS

    ) {

        epochCompleted = buildEpoch();

        clearWindow();
    }


    // 9. YENI ORNEGI EKLE

    addSample(data);

    return epochCompleted;
}


// SON GECERLI EPOK

const EEGFeatures&
FeatureExtractor::getFeatures() const {

    return latest;
}


bool FeatureExtractor::hasFeatures() const {

    return latestValid;
}


// DURUM RAPORU

void FeatureExtractor::printStatus() const {

    Serial.println("========================");
    Serial.println("FEATURE EXTRACTOR");

    if (!latestValid) {

        Serial.println("No valid epoch.");

        Serial.println("========================");

        return;
    }

    Serial.print("Epoch: ");
    Serial.println(latest.sequence);

    Serial.print("Samples: ");
    Serial.println(latest.sampleCount);


    Serial.print("Delta: ");
    Serial.println(latest.delta, 3);

    Serial.print("Theta: ");
    Serial.println(latest.theta, 3);

    Serial.print("Alpha: ");
    Serial.println(latest.alpha, 3);

    Serial.print("Beta: ");
    Serial.println(latest.beta, 3);

    Serial.print("Gamma: ");
    Serial.println(latest.gamma, 3);


    Serial.print("Theta/Beta: ");
    Serial.println(latest.thetaBeta, 4);

    Serial.print("Theta/Alpha: ");
    Serial.println(latest.thetaAlpha, 4);

    Serial.print("Engagement Index: ");
    Serial.println(latest.engagementIndex, 4);


    Serial.println("ML Features:");


    for (int i = 0; i < ML_FEATURE_COUNT; i++) {

        Serial.print(i);

        Serial.print(": ");

        Serial.println(

            latest.mlValues[i],

            6
        );
    }

    Serial.println("========================");
}


// SENTETIK TEST VERISI OLUSTUR

static EEGData makeTestSample(

    uint32_t sequence,

    uint32_t timestamp

) {

    EEGData data;

    data.hasBands = true;

    data.hasSignalQuality = true;

    data.poorSignal = 0;

    data.bandsSequence = sequence;

    data.bandsTimestamp = timestamp;

    data.signalTimestamp = timestamp;


    data.bands.delta = 1000;
    data.bands.theta = 2000;

    data.bands.lowAlpha = 3000;
    data.bands.highAlpha = 4000;

    data.bands.lowBeta = 5000;
    data.bands.highBeta = 6000;

    data.bands.lowGamma = 7000;
    data.bands.midGamma = 8000;

    return data;
}


// SELF TEST

void FeatureExtractor::runSelfTest() {

    Serial.println("FEATURE EXTRACTOR SELF TEST");


    // TEST 1 - SABIT EEG DEGERLERI

    FeatureExtractor test;

    uint32_t completedEpochs = 0;

    bool duplicateOK = true;


    for (uint32_t i = 0; i <= 10; i++) {

        uint32_t timestamp = i * 1000;

        EEGData data = makeTestSample(

            i + 1,

            timestamp
        );


        if (test.update(

            data,
            true,
            1,
            0,
            timestamp

        )) {

            completedEpochs++;
        }


        // Ayni paketi ikinci kez gonder

        if (test.update(

            data,
            true,
            1,
            0,
            timestamp

        )) {

            duplicateOK = false;
        }
    }


    const EEGFeatures& f = test.getFeatures();


    bool mathOK =

        test.hasFeatures() &&

        completedEpochs == 1 &&

        f.sampleCount == 10 &&

        fabsf(f.alpha - 7000.0f) < 0.01f &&

        fabsf(f.beta - 11000.0f) < 0.01f &&

        fabsf(f.gamma - 15000.0f) < 0.01f &&

        fabsf(f.thetaBeta - 0.181818f) < 0.001f &&

        fabsf(f.thetaAlpha - 0.285714f) < 0.001f &&

        fabsf(f.engagementIndex - 1.222222f)
            < 0.001f &&

        fabsf(

            f.mlValues[ML_THETA] -
            log10f(2001.0f)

        ) < 0.0001f;


    Serial.print("Epoch and math test: ");

    Serial.println(mathOK ? "PASS" : "FAIL");


    Serial.print("Duplicate packet test: ");

    Serial.println(duplicateOK ? "PASS" : "FAIL");


    test.printStatus();


    // TEST 2 - DEGISKEN THETA ORTALAMASI

    FeatureExtractor averageTest;


    for (uint32_t i = 0; i <= 10; i++) {

        uint32_t timestamp = i * 1000;

        EEGData data = makeTestSample(

            i + 1,

            timestamp
        );

        data.bands.theta = 2000 + i * 100;

        averageTest.update(

            data,
            true,
            1,
            0,
            timestamp
        );
    }


    bool averageOK =

        averageTest.hasFeatures() &&

        fabsf(

            averageTest.getFeatures().theta -

            2450.0f

        ) < 0.01f;


    Serial.print("Variable average test: ");

    Serial.println(averageOK ? "PASS" : "FAIL");


    // TEST 3 - KALITESIZ SINYAL

    EEGData badSignal = makeTestSample(

        12,

        11000
    );

    badSignal.poorSignal = 100;


    bool qualityOK =

        !test.update(

            badSignal,
            true,
            1,
            0,
            11000

        ) &&

        !test.hasFeatures();


    Serial.print("Signal quality rejection: ");

    Serial.println(qualityOK ? "PASS" : "FAIL");


    // TEST 4 - VERI AKISI KESINTISI

    FeatureExtractor gapTest;

    bool gapEpochCreated = false;


    for (uint32_t i = 0; i < 8; i++) {

        uint32_t timestamp =

            i < 5

            ? i * 1000

            : (i + 3) * 1000;


        EEGData data = makeTestSample(

            i + 1,

            timestamp
        );


        if (gapTest.update(

            data,
            true,
            1,
            0,
            timestamp

        )) {

            gapEpochCreated = true;
        }
    }


    bool gapOK =

        !gapEpochCreated &&

        !gapTest.hasFeatures();


    Serial.print("Data gap rejection: ");

    Serial.println(gapOK ? "PASS" : "FAIL");


    // GENEL TEST SONUCU

    bool allOK =

        mathOK &&

        duplicateOK &&

        averageOK &&

        qualityOK &&

        gapOK;


    Serial.println(

        allOK

        ? "FEATURE SELF TEST: PASS"

        : "FEATURE SELF TEST: FAIL"
    );
}