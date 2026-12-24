#include "Config.h"
#include "Secrets.h"

#include "EEGTelemetry.h"
#include "DisplayManager.h"
#include "SessionManager.h"
#include "WiFiManager.h"
#include "MQTTManager.h"
#include "BluetoothManager.h"
#include "EEGManager.h"
#include "FeatureExtractor.h"
#include "MLManager.h"

#include <esp_random.h>
#include <esp_heap_caps.h>
#include <esp_rom_sys.h>
#include <math.h>


// ==========================================
// SISTEM MODULLERI
// ==========================================

DisplayManager display;
SessionManager session;
WiFiManager wifi;
MQTTManager mqtt;
BluetoothManager bluetooth;
EEGManager eegManager;
FeatureExtractor featureExtractor;
MLManager mlManager;


// ==========================================
// SISTEM DEGISKENLERI
// ==========================================

unsigned long lastUpdate = 0;
unsigned long lastPublish = 0;

uint32_t mlConnectionEpoch = 0;
uint32_t mlDroppedBytes = 0;
uint32_t mlStreamStartMs = 0;

char sessionId[17] = "";


// ==========================================
// BLUETOOTH BASLATMA KONTROLU
// ==========================================

bool bluetoothStarted = false;
bool bluetoothAttempted = false;

unsigned long systemStartMs = 0;
unsigned long bluetoothStartMs = 0;

bool bluetoothMemoryReported = false;

static constexpr unsigned long
    BT_START_TIMEOUT_MS = 45000UL;


// ==========================================
// MEMORY ALLOCATION ERROR CALLBACK
// ==========================================

void memoryFailed(
    size_t requestedSize,
    uint32_t caps,
    const char* functionName
) {

    esp_rom_printf(
        "\n"
        "================================\n"
        "SUDDMIND MEMORY ERROR\n"
        "================================\n"
        "Requested bytes: %u\n"
        "Function: %s\n"
        "Capabilities: 0x%x\n"
        "================================\n",

        (unsigned int)requestedSize,

        functionName
            ? functionName
            : "unknown",

        (unsigned int)caps
    );
}


// ==========================================
// DETAYLI RAM ANALIZI
// ==========================================

void printHeapStatus() {

    Serial.println();
    Serial.println("----------------------------");
    Serial.println("SUDDMIND MEMORY STATUS");
    Serial.println("----------------------------");

    Serial.print("Total Heap: ");
    Serial.println(ESP.getHeapSize());

    Serial.print("Free Heap: ");
    Serial.println(ESP.getFreeHeap());

    Serial.print("Minimum Free Heap: ");
    Serial.println(ESP.getMinFreeHeap());

    Serial.print("Max Alloc Heap: ");
    Serial.println(ESP.getMaxAllocHeap());

    Serial.print("Internal 8-bit Free: ");

    Serial.println(
        heap_caps_get_free_size(
            MALLOC_CAP_INTERNAL |
            MALLOC_CAP_8BIT
        )
    );

    Serial.print("Largest Internal Block: ");

    Serial.println(
        heap_caps_get_largest_free_block(
            MALLOC_CAP_INTERNAL |
            MALLOC_CAP_8BIT
        )
    );

    Serial.print("DMA Free Heap: ");

    Serial.println(
        heap_caps_get_free_size(
            MALLOC_CAP_DMA
        )
    );

    Serial.print("Total PSRAM: ");
    Serial.println(ESP.getPsramSize());

    Serial.print("Free PSRAM: ");
    Serial.println(ESP.getFreePsram());

    Serial.println("----------------------------");
}


// ==========================================
// GECIKMELI BLUETOOTH BASLATMA
// ==========================================

void handleBluetoothStartup() {

    if (!bluetoothAttempted) {

        bool cloudReady =
            mqtt.isConnected();

        bool timeoutReached =
            millis() - systemStartMs
            >= BT_START_TIMEOUT_MS;

        if (!cloudReady && !timeoutReached) {

            return;
        }

        bluetoothAttempted = true;

        Serial.println();
        Serial.println("============================");
        Serial.println("BLUETOOTH BASLATILIYOR");
        Serial.println("============================");

        if (cloudReady) {

            Serial.println(
                "MQTT TLS baglantisi kuruldu."
            );

        } else {

            Serial.println(
                "MQTT bekleme suresi doldu."
            );

            Serial.println(
                "Bluetooth cevrimdisi baslatiliyor."
            );
        }

        Serial.println("Bluetooth oncesi RAM:");

        printHeapStatus();

        Serial.flush();

        bluetoothStarted = bluetooth.begin(
            EEG_BT_ADDRESS,
            EEG_BT_CHANNEL
        );

        if (bluetoothStarted) {

            bluetoothStartMs = millis();

            Serial.println(
                "Bluetooth gorevi olusturuldu!"
            );

        } else {

            Serial.println(
                "BluetoothManager baslatma hatasi!"
            );

            printHeapStatus();
        }
    }


    // BLUETOOTH SONRASI RAM KONTROLU

    if (
        bluetoothStarted &&
        !bluetoothMemoryReported &&
        millis() - bluetoothStartMs >= 5000UL
    ) {

        bluetoothMemoryReported = true;

        Serial.println();
        Serial.println("============================");
        Serial.println("BLUETOOTH SONRASI DURUM");
        Serial.println("============================");

        printHeapStatus();

        Serial.print("MQTT: ");

        Serial.println(
            mqtt.isConnected()
            ? "CONNECTED"
            : "DISCONNECTED"
        );

        bluetooth.printStatus();
    }
}


// ==========================================
// YENI OTURUM KIMLIGI
// ==========================================

void createSessionId() {

    unsigned long a =
        (unsigned long)esp_random();

    unsigned long b =
        (unsigned long)esp_random();

    snprintf(
        sessionId,
        sizeof(sessionId),
        "%08lx%08lx",
        a,
        b
    );

    Serial.print("Yeni oturum ID: ");
    Serial.println(sessionId);
}


// ==========================================
// OTURUM DURUMU
// ==========================================

const char* getStateName() {

    switch (session.getState()) {

        case SessionState::IDLE:
            return "IDLE";

        case SessionState::ACTIVE:
            return "ACTIVE";

        case SessionState::WARNING:
            return "WARNING";

        case SessionState::FINISHED:
            return "FINISHED";
    }

    return "UNKNOWN";
}


// ==========================================
// Tek veri kaynagi: EEGManager ve MLManager
bool readyBanner = false;
uint32_t readySince = 0;
bool autoPausePending = false;
bool refreshNow = true;

EEGStatus signalStatus(const EEGData& e, uint32_t now) {
    if (!bluetoothStarted || !bluetooth.isConnected()) return EEGStatus::WAITING;
    if (session.getState() == SessionState::ACTIVE) {
        if (bluetooth.getConnectionEpoch() != mlConnectionEpoch ||
            bluetooth.getDroppedBytes() != mlDroppedBytes ||
            (e.hasBands && uint32_t(e.bandsTimestamp - mlStreamStartMs) >= 0x80000000UL) ||
            (e.hasSignalQuality && uint32_t(e.signalTimestamp - mlStreamStartMs) >= 0x80000000UL))
            return EEGStatus::WAITING;
    }
    if (!e.hasSignalQuality) return EEGStatus::WAITING;
    if (uint32_t(now - e.signalTimestamp) > EEG_FRESHNESS_MS) return EEGStatus::STALE;
    if (e.poorSignal >= 200) return EEGStatus::NO_SIGNAL;
    if (e.poorSignal != 0) return EEGStatus::POOR_SIGNAL;
    if (!e.hasBands) return EEGStatus::WAITING;
    if (uint32_t(now - e.bandsTimestamp) > EEG_FRESHNESS_MS) return EEGStatus::STALE;
    return EEGStatus::VALID;
}

bool isEEGSignalGood(const EEGData& e, uint32_t now) {
    return signalStatus(e, now) == EEGStatus::VALID;
}

EEGTelemetry readTelemetry() {
    EEGTelemetry out{};
    const EEGData& e = eegManager.getData();
    out.status = signalStatus(e, millis());
    if (out.status != EEGStatus::WAITING && out.status != EEGStatus::STALE)
        out.poorSignal = e.poorSignal;
    out.calibrationState = mlManager.getState();
    out.calibrationCount = mlManager.getCalibrationCount();
    out.calibrationTarget = MLManager::CALIBRATION_EPOCHS;
    if (session.getState() != SessionState::ACTIVE || !out.hasMeasurement()) return out;
    out.bands = e.bands;
    out.bandsSequence = e.bandsSequence;
    out.bandsTimestamp = e.bandsTimestamp;
    out.scoreValid = mlManager.hasScore();
    if (out.hasScore()) {
        out.coreMax = mlManager.getCoreMaxScore();
        out.coreRms = mlManager.getCoreRmsScore();
        out.globalRms = mlManager.getGlobalRmsScore();
        out.anomaly = mlManager.isAnomaly();
        for (uint8_t i=0; i<MLManager::FEATURE_COUNT; ++i)
            out.z[i] = mlManager.getBandZ(static_cast<MLBand>(i));
    }
    return out;
}

Screen chooseScreen(const EEGTelemetry& e) {
    switch (session.getState()) {
        case SessionState::IDLE: return Screen::HOME;
        case SessionState::WARNING: return Screen::WARNING;
        case SessionState::FINISHED: return Screen::REPORT;
        case SessionState::ACTIVE: break;
    }
    if (e.status == EEGStatus::WAITING) return Screen::EEG_WAITING;
    if (!e.hasMeasurement()) return Screen::SIGNAL_WARNING;
    if (e.calibrationState != MLState::READY || e.calibrationCount != e.calibrationTarget)
        return Screen::CALIBRATION;
    if (readyBanner && uint32_t(millis()-readySince) < 3000UL)
        return Screen::CALIBRATION_COMPLETE;
    return Screen::SESSION;
}

void updateDisplay() {
    const EEGTelemetry e = readTelemetry();
    DisplayData d{};
    d.duration = session.getDuration();
    d.warningCount = session.getWarningCount();
    d.wifiConnected = wifi.isConnected();
    d.bluetoothState = bluetooth.getState();
    d.mqttConnected = mqtt.isConnected();
    d.eegStatus = e.status;
    d.poorSignal = e.poorSignal;
    d.calibrationState = e.calibrationState;
    d.calibrationCount = e.calibrationCount;
    d.calibrationTarget = e.calibrationTarget;
    float beta = float(e.bands.lowBeta) + float(e.bands.highBeta);
    d.thetaBetaValid = e.hasMeasurement() && beta > 0;
    if (d.thetaBetaValid) d.thetaBeta = float(e.bands.theta) / beta;
    d.scoreValid = e.hasScore();
    d.anomalyScore = e.coreMax;
    d.anomaly = e.hasAnomaly();
    if (session.getState() == SessionState::WARNING) {
        d.feedbackText = mqtt.feedbackFor(sessionId, d.warningCount);
        d.aiFeedbackAvailable = d.feedbackText != nullptr;
    }
    display.render(chooseScreen(e), d);
}

void publishTelemetry() {
    if (!mqtt.isConnected()) return;
    const EEGTelemetry e = readTelemetry();
    mqtt.publishData(e, getStateName(), sessionId,
                     session.getDuration(), session.getWarningCount());
}

// FEATURE EXTRACTOR -> ML MANAGER
// ==========================================

bool updateMLFromFeatures(
    MLManager& model,
    const EEGFeatures& features
) {

    float bandPowers[MLManager::FEATURE_COUNT] = {

        features.delta,
        features.theta,

        features.lowAlpha,
        features.highAlpha,

        features.lowBeta,
        features.highBeta,

        features.lowGamma,
        features.midGamma
    };

    return model.update(
        bandPowers,
        MLManager::FEATURE_COUNT,
        features.sequence,
        features.windowEndMs
    );
}


// ==========================================
// EEG PENCERESINI SIFIRLA
// ==========================================

void resetMLWindow() {

    featureExtractor.reset();

    mlManager.resetStream();

    mlStreamStartMs = millis();
    readyBanner = false;
    autoPausePending = false;
    refreshNow = true;
}


// ==========================================
// GERCEK EEG VE MACHINE LEARNING
// ==========================================

void updateEEGAndML() {

    if (!bluetoothStarted) {

        return;
    }

    eegManager.update(bluetooth);

    if (session.getState() != SessionState::ACTIVE) {

        return;
    }

    bool connected =
        bluetooth.isConnected();

    uint32_t connectionEpoch =
        bluetooth.getConnectionEpoch();

    uint32_t droppedBytes =
        bluetooth.getDroppedBytes();


    // BLUETOOTH BAGLANTI DEGISIMI

    if (connectionEpoch != mlConnectionEpoch) {

        mlConnectionEpoch = connectionEpoch;

        mlDroppedBytes = droppedBytes;

        resetMLWindow();

        mlManager.startCalibration();

        Serial.println(
            "Bluetooth baglanti durumu degisti."
        );

        Serial.println(
            "ML kalibrasyonu sifirlandi."
        );
    }


    // VERI KAYBI KONTROLU

    else if (droppedBytes != mlDroppedBytes) {

        mlDroppedBytes = droppedBytes;

        resetMLWindow();

        Serial.println(
            "EEG veri kaybi! Pencere sifirlandi."
        );
    }


    // GERCEK EEG VERISI

    const EEGData& eeg =
        eegManager.getData();

    uint32_t now = millis();


    // ESKI VERILERI REDDET

    if (
        (
            eeg.hasBands &&

            static_cast<uint32_t>(
                eeg.bandsTimestamp - mlStreamStartMs
            ) >= 0x80000000UL
        )

        ||

        (
            eeg.hasSignalQuality &&

            static_cast<uint32_t>(
                eeg.signalTimestamp - mlStreamStartMs
            ) >= 0x80000000UL
        )
    ) {

        mlManager.invalidateScore();

        mlManager.tick(now);

        return;
    }


    // SINYAL KALITESI

    bool signalGood =
        isEEGSignalGood(eeg, now);

    if (!signalGood) {

        mlManager.invalidateScore();
    }


    // FEATURE EXTRACTION

    bool newFeatures = featureExtractor.update(
        eeg,
        connected,
        connectionEpoch,
        droppedBytes,
        now
    );


    // YENI GECERLI EEG EPOKU

    if (
        newFeatures &&
        signalGood &&
        featureExtractor.hasFeatures()
    ) {

        Serial.println();
        Serial.println("=========================");
        Serial.println("GERCEK EEG EPOKU HAZIR");
        Serial.println("=========================");

        featureExtractor.printStatus();

        const EEGFeatures& features =
            featureExtractor.getFeatures();

        const bool wasReady = mlManager.getState() == MLState::READY;
        bool accepted = updateMLFromFeatures(
            mlManager,
            features
        );

        if (accepted) {

            mlManager.printStatus();

            refreshNow = true;
            if (!wasReady && mlManager.getState() == MLState::READY) {
                readySince = millis();
                readyBanner = true;
                Serial.println("Kalibrasyon tamamlandi!");
            }

            // MLManager ardisik iki pencere kosulunu kendisi denetler.
            if (mlManager.hasScore() && mlManager.isAnomaly()) {
                autoPausePending = true;

                Serial.println(
                    "ML: Kisisel EEG referansindan sapma!"
                );
            }

        } else {

            Serial.println(
                "ML: Epok kabul edilmedi."
            );
        }
    }

    mlManager.tick(now);
}


// ==========================================
// GENEL SISTEM DURUMU
// ==========================================

void printSystemStatus() {

    Serial.println();
    Serial.println("============================");
    Serial.println("SUDDMIND SYSTEM STATUS");
    Serial.println("============================");

    Serial.print("WiFi: ");

    Serial.println(
        wifi.isConnected()
        ? "CONNECTED"
        : "DISCONNECTED"
    );

    Serial.print("MQTT: ");

    Serial.println(
        mqtt.isConnected()
        ? "CONNECTED"
        : "DISCONNECTED"
    );

    Serial.print("Bluetooth Task: ");

    if (bluetoothStarted) {

        Serial.println("STARTED");

    } else if (bluetoothAttempted) {

        Serial.println("START FAILED");

    } else {

        Serial.println("WAITING FOR MQTT");
    }

    Serial.print("Session: ");
    Serial.println(getStateName());

    Serial.print("Uptime: ");
    Serial.print(millis() / 1000);
    Serial.println(" seconds");

    printHeapStatus();

    Serial.println("TFT/MQTT: NEUROSKY");
    Serial.println("EEG/ML INPUT: NEUROSKY");

    if (bluetoothStarted) {

        bluetooth.printStatus();
    }

    eegManager.printStatus();

    const EEGData& eeg =
        eegManager.getData();

    Serial.print("EEG Quality Gate: ");

    Serial.println(
        isEEGSignalGood(eeg, millis())
        ? "PASS"
        : "FAIL"
    );

    featureExtractor.printStatus();

    mlManager.printStatus();

    Serial.println("============================");
}


// ==========================================
// ML ENTEGRASYON TESTI
// ==========================================

void runMLIntegrationTest() {

    Serial.println("========================");
    Serial.println("ML INTEGRATION TEST");

    MLManager test;

    test.startCalibration();

    EEGFeatures features;

    features.delta = 0;
    features.theta = 9;

    features.lowAlpha = 99;
    features.highAlpha = 999;

    features.lowBeta = 9999;
    features.highBeta = 99999;

    features.lowGamma = 999999;
    features.midGamma = 9999999;

    bool ok = true;

    for (uint32_t i = 1; i <= 18; i++) {

        features.sequence = i;
        features.sampleCount = 10;

        features.windowStartMs =
            (i - 1) * 10000;

        features.windowEndMs =
            i * 10000;

        if (!updateMLFromFeatures(test, features)) {

            ok = false;
        }
    }

    for (uint8_t i = 0; i < 8; i++) {

        double learned = test.getMeanLog(
            static_cast<MLBand>(i)
        );

        if (
            !isfinite(learned) ||
            fabs(learned - i) >= 0.0001
        ) {

            ok = false;
        }
    }

    if (
        test.getState() != MLState::READY ||
        test.getCalibrationCount() != 18
    ) {

        ok = false;
    }

    Serial.println(
        ok
        ? "Eight band mapping: PASS"
        : "Eight band mapping: FAIL"
    );

    test.printStatus();

    Serial.println(
        ok
        ? "ML INTEGRATION TEST: PASS"
        : "ML INTEGRATION TEST: FAIL"
    );
}


// ==========================================
// SETUP
// ==========================================

void setup() {

    Serial.begin(SERIAL_BAUD);

    systemStartMs = millis();


    // BELLEK HATA YAKALAMA SISTEMI

    esp_err_t memoryHookResult =
        heap_caps_register_failed_alloc_callback(
            memoryFailed
        );

    if (memoryHookResult == ESP_OK) {

        Serial.println(
            "Memory diagnostic hook: ACTIVE"
        );

    } else {

        Serial.print(
            "Memory diagnostic hook error: "
        );

        Serial.println(memoryHookResult);
    }

    Serial.println();
    Serial.println("============================");
    Serial.println("SUDDMIND BASLATILIYOR");
    Serial.println("============================");

    Serial.println("Baslangic RAM:");

    printHeapStatus();


    // TFT EKRAN

    display.begin();

    updateDisplay();


    // FEATURE EXTRACTION VE ML

    featureExtractor.reset();

    mlManager.stop();


    // MQTT

    mqtt.begin();


    // WIFI

    wifi.begin(
        WIFI_SSID,
        WIFI_PASSWORD
    );


    // BLUETOOTH

    Serial.println(
        "Bluetooth MQTT baglantisini bekliyor..."
    );


    // SISTEM KOMUTLARI

    Serial.println();
    Serial.println("============================");
    Serial.println("SUDDMIND SISTEMI HAZIR");
    Serial.println("============================");

    Serial.println("s: Oturum baslat");
    Serial.println("a: Mola uyarisi");
    Serial.println("n: Oturuma devam et");
    Serial.println("e: Oturumu bitir");
    Serial.println("r: Ana ekran");

    Serial.println("b: Bluetooth durumu");
    Serial.println("g: EEG durumu");
    Serial.println("t: EEG parser testi");

    Serial.println("f: Feature Extractor testi");
    Serial.println("p: Feature Extractor durumu");

    Serial.println("m: ML Manager testi");
    Serial.println("l: ML Manager durumu");
    Serial.println("i: ML entegrasyon testi");

    Serial.println("v: Genel sistem durumu");
    Serial.println("h: RAM durumu");

    Serial.println("============================");
}


// ==========================================
// LOOP
// ==========================================

void loop() {


    // 1. WIFI

    wifi.update();


    // 2. MQTT VE TLS

    mqtt.setFeedbackContext(
        session.getState() == SessionState::WARNING ? sessionId : nullptr,
        session.getWarningCount()
    );
    mqtt.update(wifi.isConnected());
    if (mqtt.takeFeedbackChange()) {
        updateDisplay();
        lastUpdate = millis();
    }


    // 3. BLUETOOTH

    handleBluetoothStartup();


    // 4. EEG VE MACHINE LEARNING

    updateEEGAndML();


    if (autoPausePending) {
        autoPausePending = false;
        if (session.getState() == SessionState::ACTIVE && readTelemetry().hasAnomaly()) {
            // Once skoru ACTIVE olarak, sonra mola durumunu yayinla.
            publishTelemetry();
            if (session.warning()) resetMLWindow();
        }
    }
    if (readyBanner && uint32_t(millis()-readySince) >= 3000UL) {
        readyBanner = false;
        refreshNow = true;
    }

    // 5. BAGLANTI IKONLARI

    display.updateConnectionIcons(
        wifi.isConnected(),
        bluetooth.getState(),
        mqtt.isConnected()
    );


    // 6. SERI KOMUTLAR

    if (Serial.available()) {

        char command = Serial.read();

        bool changed = false;

        switch (command) {

            case 's':
                changed = session.start();
                break;

            case 'a':
                changed = session.warning();
                break;

            case 'n':
                changed = session.resume();
                break;

            case 'e':
                changed = session.finish();
                break;

            case 'r':
                changed = session.reset();
                break;

            case 'b':

                if (bluetoothStarted) {

                    bluetooth.printStatus();

                } else {

                    Serial.println(
                        "Bluetooth henuz baslamadi."
                    );
                }

                break;

            case 'g':
                eegManager.printStatus();
                break;

            case 't':
                EEGManager::runSelfTest();
                break;

            case 'f':
                FeatureExtractor::runSelfTest();
                break;

            case 'p':
                featureExtractor.printStatus();
                break;

            case 'm':
                MLManager::runSelfTest();
                break;

            case 'l':
                mlManager.printStatus();
                break;

            case 'i':
                runMLIntegrationTest();
                break;

            case 'v':
                printSystemStatus();
                break;

            case 'h':
                printHeapStatus();
                break;
        }


        // OTURUM DURUMU DEGISIMI

        if (changed) {

            if (command == 's') {

                createSessionId();

                resetMLWindow();

                mlManager.startCalibration();

                mlConnectionEpoch =
                    bluetooth.getConnectionEpoch();

                mlDroppedBytes =
                    bluetooth.getDroppedBytes();

                Serial.println(
                    "ML kalibrasyonu baslatildi."
                );

                Serial.println(
                    "18 gecerli EEG epoku bekleniyor."
                );
            }

            if (
                command == 'a' ||
                command == 'n'
            ) {

                resetMLWindow();
            }

            if (command == 'e') {

                mlManager.printStatus();

                mlManager.stop();

                featureExtractor.reset();
            }

            if (command == 'r') {

                sessionId[0] = '\0';

                mlManager.stop();

                featureExtractor.reset();
            }

            refreshNow = true;
        }
    }

    // Gecislerde hemen, diger zamanlarda normal araliklarla guncelle.
    if (refreshNow || millis() - lastUpdate >= DISPLAY_INTERVAL_MS) {
        lastUpdate = millis();
        updateDisplay();
    }
    if (refreshNow || millis() - lastPublish >= MQTT_INTERVAL_MS) {
        lastPublish = millis();
        publishTelemetry();
    }
    refreshNow = false;
}
