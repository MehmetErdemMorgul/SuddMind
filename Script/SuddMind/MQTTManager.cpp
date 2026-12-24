#include "MQTTManager.h"
#include "Secrets.h"
#include "Certificate.h"

#include <esp_random.h>
#include <Preferences.h>
#include <time.h>
#include <math.h>
#include <stdarg.h>
#include <string.h>


// ==========================================
// MQTT VE TLS AYARLARI
// ==========================================

static constexpr unsigned long
    RECONNECT_INTERVAL = 15000UL;

static constexpr uint16_t
    MQTT_BUFFER_SIZE = 1024;

static constexpr int
    TLS_RX_BUFFER = 4096;

static constexpr int
    TLS_TX_BUFFER = 1024;


// ==========================================
// CONSTRUCTOR
// ==========================================

MQTTManager::MQTTManager()
    : client(secureClient) {
}


// ==========================================
// RAM KONTROLU
// ==========================================

void MQTTManager::printMemory() {

    Serial.println("------------------------");

    Serial.print("Free Heap: ");
    Serial.println(ESP.getFreeHeap());

    Serial.print("Minimum Free Heap: ");
    Serial.println(ESP.getMinFreeHeap());

    Serial.print("Max Alloc Heap: ");
    Serial.println(ESP.getMaxAllocHeap());

    Serial.println("------------------------");
}


// ==========================================
// SISTEM SAATI KONTROLU
// ==========================================

bool MQTTManager::clockReady() {

    time_t now = time(nullptr);

    return now >= 1735689600;
}


// ==========================================
// EEG DURUM ISIMLERI
// ==========================================

const char* MQTTManager::getEEGStatusName(
    EEGStatus status
) {

    switch (status) {

        case EEGStatus::WAITING:
            return "WAITING";

        case EEGStatus::NO_SIGNAL:
            return "NO_SIGNAL";

        case EEGStatus::POOR_SIGNAL:
            return "POOR_SIGNAL";

        case EEGStatus::STALE:
            return "STALE";

        case EEGStatus::VALID:
            return "VALID";
    }

    return "UNKNOWN";
}


// ==========================================
// ML KALIBRASYON DURUMU
// ==========================================

const char* MQTTManager::getCalibrationStateName(
    MLState state
) {

    switch (state) {

        case MLState::IDLE:
            return "IDLE";

        case MLState::CALIBRATING:
            return "CALIBRATING";

        case MLState::READY:
            return "READY";
    }

    return "UNKNOWN";
}


// ==========================================
// MQTT VE TLS HATA ANALIZI
// ==========================================

void MQTTManager::printError(int errorCode) {

    Serial.println();
    Serial.println("============================");
    Serial.println("MQTT CONNECTION ERROR");
    Serial.println("============================");

    Serial.print("MQTT hata kodu: ");
    Serial.println(errorCode);

    switch (errorCode) {

        case -4:

            Serial.println(
                "MQTT baglanti zaman asimi."
            );

            break;

        case -3:

            Serial.println(
                "MQTT baglantisi kaybedildi."
            );

            break;

        case -2:

            Serial.println(
                "TCP veya TLS baglantisi kurulamadi."
            );

            break;

        case -1:

            Serial.println(
                "MQTT baglantisi kesik."
            );

            break;

        case 1:

            Serial.println(
                "MQTT protokol hatasi."
            );

            break;

        case 2:

            Serial.println(
                "Client ID reddedildi."
            );

            break;

        case 3:

            Serial.println(
                "Broker kullanilamiyor."
            );

            break;

        case 4:

            Serial.println(
                "Kullanici adi veya sifre hatali."
            );

            break;

        case 5:

            Serial.println(
                "MQTT erisim yetkisi reddedildi."
            );

            break;

        default:

            Serial.println(
                "Bilinmeyen MQTT hatasi."
            );

            break;
    }


    // BEARSSL HATA KONTROLU

    char errorBuffer[128] = {};

    int tlsError = secureClient.getLastSSLError(
        errorBuffer,
        sizeof(errorBuffer)
    );

    Serial.print("BearSSL hata kodu: ");
    Serial.println(tlsError);

    if (errorBuffer[0] != '\0') {

        Serial.print("BearSSL aciklama: ");
        Serial.println(errorBuffer);
    }

    printMemory();
}


// ==========================================
// MQTT BASLATMA
// ==========================================

void MQTTManager::begin() {

    Preferences preferences;

    String deviceId = "";

    bool storageReady = preferences.begin(
        "suddmind",
        false
    );

    if (storageReady) {

        deviceId = preferences.getString(
            "mqtt_id",
            ""
        );
    }


    // KALICI CIHAZ KIMLIGI

    if (deviceId.length() != 16) {

        unsigned long a =
            (unsigned long)esp_random();

        unsigned long b =
            (unsigned long)esp_random();

        char generatedId[17];

        snprintf(
            generatedId,
            sizeof(generatedId),
            "%08lx%08lx",
            a,
            b
        );

        deviceId = generatedId;

        if (storageReady) {

            size_t saved = preferences.putString(
                "mqtt_id",
                deviceId
            );

            if (saved > 0) {

                Serial.println(
                    "Cihaz kimligi kaydedildi!"
                );

            } else {

                Serial.println(
                    "Kimlik kaydedilemedi!"
                );
            }

        } else {

            Serial.println(
                "Kalici bellek acilamadi!"
            );
        }
    }

    if (storageReady) {

        preferences.end();
    }


    // MQTT CLIENT ID

    snprintf(
        clientId,
        sizeof(clientId),
        "SuddMind-%s",
        deviceId.c_str()
    );


    // TELEMETRI TOPIC

    snprintf(
        topic,
        sizeof(topic),
        "suddmind/%s/telemetry",
        deviceId.c_str()
    );


    // AI FEEDBACK TOPIC

    snprintf(
        feedbackTopic,
        sizeof(feedbackTopic),
        "suddmind/%s/feedback",
        deviceId.c_str()
    );


    // ======================================
    // BEARSSL YAPILANDIRMASI
    // ======================================

    secureClient.setClient(
        &wifiClient
    );

    secureClient.setBufferSizes(
        TLS_RX_BUFFER,
        TLS_TX_BUFFER
    );

    secureClient.setDebugLevel(1);

    secureClient.setCACert(
        MQTT_CA_CERT
    );


    // ======================================
    // MQTT BROKER AYARLARI
    // ======================================

    client.setServer(
        MQTT_HOST,
        MQTT_CLOUD_PORT
    );

    client.setCallback([this](char* name, uint8_t* bytes, unsigned int length) {
        receiveFeedback(name, bytes, length);
    });
    client.setKeepAlive(30);

    client.setSocketTimeout(5);

    if (!client.setBufferSize(MQTT_BUFFER_SIZE)) {

        Serial.println(
            "MQTT buffer ayarlanamadi!"
        );

        initialized = false;

        return;
    }

    initialized = true;


    // SISTEM BILGILERI

    Serial.println();
    Serial.println("============================");
    Serial.println("SUDDMIND CLOUD MQTT");
    Serial.println("============================");

    Serial.print("Broker: ");
    Serial.println(MQTT_HOST);

    Serial.print("Port: ");
    Serial.println(MQTT_CLOUD_PORT);

    Serial.print("Client ID: ");
    Serial.println(clientId);

    Serial.print("Telemetry Topic: ");
    Serial.println(topic);

    Serial.print("Feedback Topic: ");
    Serial.println(feedbackTopic);

    Serial.println("TLS Engine: BearSSL");

    Serial.print("TLS RX Buffer: ");
    Serial.println(TLS_RX_BUFFER);

    Serial.print("TLS TX Buffer: ");
    Serial.println(TLS_TX_BUFFER);

    Serial.print("MQTT Buffer: ");
    Serial.println(MQTT_BUFFER_SIZE);

    Serial.println("CA Certificate: CONFIGURED");

    Serial.println("EEG SOURCE: NEUROSKY");

    Serial.println("============================");

    printMemory();
}


// ==========================================
// MQTT BAGLANTI YONETIMI
// ==========================================

void MQTTManager::update(
    bool wifiConnected
) {

    if (!initialized) {

        return;
    }


    // WIFI BAGLI DEGILSE

    if (!wifiConnected) {

        if (attempted) {

            if (client.connected()) {

                client.disconnect();
            }

            secureClient.stop();

            wifiClient.stop();
        }

        attempted = false;

        clockStarted = false;

        return;
    }


    // NTP SAAT SENKRONIZASYONU

    if (!clockStarted) {

        Serial.println(
            "NTP saat senkronizasyonu basliyor..."
        );

        configTime(
            0,
            0,
            "pool.ntp.org",
            "time.google.com",
            "time.cloudflare.com"
        );

        clockStarted = true;

        return;
    }


    // GECERLI SAAT BEKLE

    if (!clockReady()) {

        static unsigned long lastClockLog = 0;

        if (millis() - lastClockLog >= 5000) {

            lastClockLog = millis();

            Serial.println(
                "NTP saat bilgisi bekleniyor..."
            );
        }

        return;
    }


    // MQTT BAGLANTISI AKTIF

    if (client.connected()) {

        if (client.loop() && !subscribeSent && millis() - lastSubscribe >= 5000UL)
            subscribeFeedback();

        return;
    }


    // YENIDEN BAGLANMA KONTROLU

    unsigned long now = millis();

    if (
        attempted &&
        now - lastAttempt < RECONNECT_INTERVAL
    ) {

        return;
    }

    attempted = true;

    lastAttempt = now;


    // SERTIFIKA ZAMANI

    secureClient.setX509Time(
        static_cast<uint32_t>(time(nullptr))
    );


    // EMQX CLOUD BAGLANTISI

    Serial.println();
    Serial.println("============================");
    Serial.println("EMQX CLOUD BAGLANTISI");
    Serial.println("============================");

    Serial.println("TLS Engine: BearSSL");

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());

    Serial.print("WiFi RSSI: ");
    Serial.println(WiFi.RSSI());

    Serial.println("TLS oncesi bellek:");

    printMemory();

    uint32_t heapBefore =
        ESP.getFreeHeap();


    // MQTT BAGLANTISI

    bool result = client.connect(
        clientId,
        MQTT_USERNAME,
        MQTT_PASSWORD
    );

    if (result) {

        subscribeFeedback();
        uint32_t heapAfter =
            ESP.getFreeHeap();

        Serial.println();
        Serial.println("============================");
        Serial.println("EMQX CLOUD BAGLANDI!");
        Serial.println("BEARSSL TLS BASARILI!");
        Serial.println("============================");

        Serial.print("Topic: ");
        Serial.println(topic);

        Serial.println("TLS sonrasi bellek:");

        printMemory();

        int32_t memoryDifference =
            static_cast<int32_t>(heapBefore) -
            static_cast<int32_t>(heapAfter);

        Serial.print("MQTT/TLS RAM farki: ");
        Serial.print(memoryDifference);
        Serial.println(" byte");

    } else {

        Serial.println(
            "EMQX Cloud baglantisi basarisiz!"
        );

        printError(client.state());

        secureClient.stop();

        wifiClient.stop();
    }

    lastAttempt = millis();
}


// ==========================================
// MQTT BAGLANTI DURUMU
// ==========================================

bool MQTTManager::isConnected() {

    return initialized && client.connected();
}


// ==========================================
// GUVENLI JSON PAKET OLUSTURUCU
// ==========================================

struct SuddMindPacket {

    char buf[976];

    size_t n = 0;

    bool ok = true;


    // Tampon tasmasini engeller

    void add(const char* fmt, ...) {

        if (!ok) {

            return;
        }

        va_list args;

        va_start(args, fmt);

        int k = vsnprintf(
            buf + n,
            sizeof(buf) - n,
            fmt,
            args
        );

        va_end(args);

        if (
            k < 0 ||
            size_t(k) >= sizeof(buf) - n
        ) {

            ok = false;

            return;
        }

        n += size_t(k);
    }


    // Gecersiz verileri null olarak gonderir

    void number(
        bool valid,
        double x
    ) {

        if (valid && isfinite(x)) {

            add("%.6g", x);

        } else {

            add("null");
        }
    }
};


// ==========================================
// GERCEK EEG VE ML TELEMETRISI
// ==========================================

bool MQTTManager::publishData(

    const EEGTelemetry& eeg,

    const char* state,

    const char* sessionId,

    unsigned long duration,

    int warningCount

) {

    if (
        !isConnected() ||
        !state ||
        !sessionId
    ) {

        return false;
    }


    // ======================================
    // VERI GECERLILIGI
    // ======================================

    const bool active =
        strcmp(state, "ACTIVE") == 0;

    const bool live =
        active && eeg.hasMeasurement();

    bool scored =
        live &&
        eeg.hasScore() &&
        isfinite(eeg.coreMax) &&
        isfinite(eeg.coreRms) &&
        isfinite(eeg.globalRms);


    // Tum Z skorlarini kontrol et

    for (float v : eeg.z) {

        scored = scored && isfinite(v);
    }


    // ======================================
    // JSON PAKETI
    // ======================================

    SuddMindPacket p;


    // CIHAZ VE OTURUM BILGILERI

    p.add(
        "{"
        "\"device\":\"SuddMind\","
        "\"data_source\":\"neurosky\","
        "\"units\":\"neurosky_units\","
        "\"sequence\":%lu,"
        "\"state\":\"%s\","
        "\"session_id\":\"%s\","
        "\"duration_s\":%lu,"
        "\"warning_count\":%d,"
        "\"eeg_status\":\"%s\","
        "\"signal_quality\":",

        sequence,

        state,

        sessionId,

        duration / 1000UL,

        warningCount,

        getEEGStatusName(eeg.status)
    );


    // SINYAL KALITESI

    p.number(
        eeg.poorSignal >= 0,
        eeg.poorSignal
    );


    // ======================================
    // KALIBRASYON BILGILERI
    // ======================================

    p.add(
        ",\"calibration_state\":\"%s\","
        "\"calibration_count\":%u,"
        "\"calibration_target\":%u,"
        "\"measurement_valid\":%s",

        getCalibrationStateName(
            eeg.calibrationState
        ),

        unsigned(eeg.calibrationCount),

        unsigned(eeg.calibrationTarget),

        live ? "true" : "false"
    );


    // ======================================
    // GERCEK EEG BANTLARI
    // ======================================

    if (live) {

        const auto& b = eeg.bands;


        // BIRLESIK ALPHA

        const double a =
            double(b.lowAlpha) +
            b.highAlpha;


        // BIRLESIK BETA

        const double beta =
            double(b.lowBeta) +
            b.highBeta;


        // BIRLESIK GAMMA

        const double g =
            double(b.lowGamma) +
            b.midGamma;


        // EEG BANTLARINI EKLE

        p.add(

            ",\"bands_sequence\":%lu,"

            "\"bands_timestamp_ms\":%lu,"

            "\"bands\":{"

                "\"delta\":%lu,"
                "\"theta\":%lu,"
                "\"alpha\":%.0f,"
                "\"beta\":%.0f,"
                "\"gamma\":%.0f"

            "},"

            "\"subbands\":{"

                "\"low_alpha\":%lu,"
                "\"high_alpha\":%lu,"

                "\"low_beta\":%lu,"
                "\"high_beta\":%lu,"

                "\"low_gamma\":%lu,"
                "\"mid_gamma\":%lu"

            "}",

            (unsigned long)eeg.bandsSequence,

            (unsigned long)eeg.bandsTimestamp,

            (unsigned long)b.delta,

            (unsigned long)b.theta,

            a,

            beta,

            g,

            (unsigned long)b.lowAlpha,

            (unsigned long)b.highAlpha,

            (unsigned long)b.lowBeta,

            (unsigned long)b.highBeta,

            (unsigned long)b.lowGamma,

            (unsigned long)b.midGamma
        );


        // ==================================
        // THETA / BETA
        // ==================================

        p.add(",\"theta_beta\":");

        p.number(
            beta > 0,

            beta > 0
            ? b.theta / beta
            : 0
        );


        // ==================================
        // THETA / ALPHA
        // ==================================

        p.add(",\"theta_alpha\":");

        p.number(
            a > 0,

            a > 0
            ? b.theta / a
            : 0
        );


        // ==================================
        // ENGAGEMENT INDEX
        // ==================================

        const double den =
            a + b.theta;

        p.add(",\"engagement_index\":");

        p.number(
            den > 0,

            den > 0
            ? beta / den
            : 0
        );

    } else {


        // EEG YOKSA SAHTE VERI URETME

        p.add(

            ",\"bands\":null,"

            "\"subbands\":null,"

            "\"theta_beta\":null,"

            "\"theta_alpha\":null,"

            "\"engagement_index\":null"
        );
    }


    // ======================================
    // ML ANOMALI SKORLARI
    // ======================================

    p.add(",\"anomaly_score\":");

    p.number(
        scored,
        eeg.coreMax
    );


    p.add(",\"core_rms\":");

    p.number(
        scored,
        eeg.coreRms
    );


    p.add(",\"global_rms\":");

    p.number(
        scored,
        eeg.globalRms
    );


    // ======================================
    // ANOMALI DURUMU
    // ======================================

    p.add(

        ",\"anomaly\":%s,"
        "\"z_scores\":",

        scored

        ? (
            eeg.hasAnomaly()
            ? "true"
            : "false"
        )

        : "null"
    );


    // ======================================
    // SEKIZ BANDIN Z SKORLARI
    // ======================================

    if (scored) {

        p.add("[");

        for (
            unsigned i = 0;
            i < MLManager::FEATURE_COUNT;
            ++i
        ) {

            if (i) {

                p.add(",");
            }

            p.number(
                true,
                eeg.z[i]
            );
        }

        p.add("]");

    } else {

        p.add("null");
    }


    // JSON KAPAT

    p.add("}");


    // ======================================
    // MQTT PAKET BOYUTU KONTROLU
    // ======================================

    if (
        !p.ok ||
        p.n + strlen(topic) + 7
            > MQTT_BUFFER_SIZE
    ) {

        Serial.println(
            "MQTT paket boyutu hatasi!"
        );

        return false;
    }


    // ======================================
    // EMQX CLOUD GONDERIMI
    // ======================================

    if (
        !client.publish(
            topic,
            p.buf,
            false
        )
    ) {

        Serial.println(
            "MQTT gonderim hatasi!"
        );

        return false;
    }


    // PAKET SAYACI

    sequence++;

    if (sequence % 10 == 0) {

        Serial.printf(
            "Cloud MQTT paket gonderildi: %lu | %u bayt\n",

            sequence,

            unsigned(p.n)
        );
    }

    return true;
}

// Sadece etkin mola icin tek bir mesaj tut. MQTT callback ve ekran
// Arduino loop gorevinde calisir. PubSubClient tamponu kalici degildir.
void MQTTManager::setFeedbackContext(const char* id, int count) {
    if (!id || strlen(id) != 16 || count < 0) {
        feedbackSession[0] = 0;
        feedbackText[0] = 0;
        feedbackChanged = false;
        return;
    }
    if (feedbackCount == count && strcmp(feedbackSession, id) == 0) return;
    memcpy(feedbackSession, id, 17);
    feedbackCount = count;
    feedbackText[0] = 0;
    feedbackChanged = false;
}

bool MQTTManager::takeFeedbackChange() {
    bool result = feedbackChanged;
    feedbackChanged = false;
    return result;
}

const char* MQTTManager::feedbackFor(const char* id, int count) const {
    if (!id || !feedbackText[0] || count != feedbackCount ||
        strcmp(id, feedbackSession) != 0) return nullptr;
    return feedbackText;
}

// SuddMind Studio publish_tft() UTF-8, ensure_ascii=False ve
// separators=(",",":") kullanir. Anahtar sirasi sabit. JSON kacis
// dizileri icermeyen, TFT fontunun destekledigi metni kabul et.
void MQTTManager::receiveFeedback(const char* name, const uint8_t* bytes,
                                  unsigned int length) {
    if (!name || !bytes || strcmp(name, feedbackTopic) != 0 ||
        !feedbackSession[0] || feedbackText[0] || length > 256) return;

    char prefix[96];
    int n = snprintf(prefix, sizeof(prefix),
        "{\"session_id\":\"%s\",\"warning_count\":%d,\"tft\":\"",
        feedbackSession, feedbackCount);
    if (n <= 0 || size_t(n) >= sizeof(prefix) || length <= unsigned(n)+2 ||
        memcmp(bytes, prefix, n) || bytes[length-2] != '"' ||
        bytes[length-1] != '}') return;

    const uint8_t* msg = bytes + n;
    const size_t size = length - n - 2;
    if (size >= sizeof(feedbackText)) return;
    unsigned chars = 0;
    bool nonSpace = false;
    for (size_t i=0; i<size;) {
        if (++chars > 55) return;
        unsigned a = msg[i++];
        if (a != ' ') nonSpace = true;
        if (a >= 32 && a <= 126 && a != 34 && a != 92) continue;
        if (i >= size) return;
        unsigned b = msg[i++];
        if ((a == 0xC3 && (b == 0x87 || b == 0xA7 || b == 0x96 ||
                            b == 0xB6 || b == 0x9C || b == 0xBC)) ||
            (a == 0xC4 && (b == 0x9E || b == 0x9F || b == 0xB0 || b == 0xB1)) ||
            (a == 0xC5 && (b == 0x9E || b == 0x9F))) continue;
        if (a == 0xE2 && b == 0x80 && i < size && msg[i] == 0x99) {
            ++i;
            continue;
        }
        return;
    }
    if (!nonSpace) return;
    memcpy(feedbackText, msg, size);
    feedbackText[size] = 0;
    feedbackChanged = true;
    Serial.println("AI FEEDBACK ALINDI");
}

void MQTTManager::subscribeFeedback() {
    lastSubscribe = millis();
    subscribeSent = client.subscribe(feedbackTopic, 0);
    Serial.println(subscribeSent ? "Feedback abonelik istegi gonderildi."
                                 : "Feedback abonelik istegi gonderilemedi.");
}

