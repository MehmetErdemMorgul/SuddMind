#include "BluetoothManager.h"
#include "Secrets.h"

#include <string.h>


// ==========================================
// BLUETOOTH BELLEK AYARLARI
// ==========================================

static constexpr uint32_t RETRY_MS = 10000;

static constexpr size_t QUEUE_BYTES = 2048;

static constexpr uint32_t TASK_BYTES = 4096;


// ==========================================
// BLUETOOTH RAM ANALIZI
// ==========================================

static void btMemory(const char* stage) {

    Serial.print(stage);

    Serial.print(" | Free: ");
    Serial.print(ESP.getFreeHeap());

    Serial.print(" | Max: ");
    Serial.println(ESP.getMaxAllocHeap());
}


// ==========================================
// HEX KARAKTER DONUSUMU
// ==========================================

static int hexValue(char c) {

    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}


// ==========================================
// MAC ADRESI COZUMLEME
// ==========================================

bool BluetoothManager::parseAddress(
    const char* mac
) {

    if (!mac || strlen(mac) != 17) {

        return false;
    }

    for (int i = 0; i < 6; ++i) {

        int hi = hexValue(mac[3 * i]);

        int lo = hexValue(mac[3 * i + 1]);

        if (hi < 0 || lo < 0) {

            return false;
        }

        if (i < 5 && mac[3 * i + 2] != ':') {

            return false;
        }

        targetAddress[i] =
            uint8_t((hi << 4) | lo);
    }

    return true;
}


// ==========================================
// BLUETOOTH BASLATMA
// ==========================================

bool BluetoothManager::begin(
    const char* mac,
    int channel
) {

    if (taskHandle || dataQueue) {

        return false;
    }

    state.store(BluetoothState::STARTING);


    // KANAL KONTROLU

    if (channel < 0 || channel > 30) {

        state.store(BluetoothState::ERROR);

        Serial.println(
            "Gecersiz SPP kanali"
        );

        return false;
    }


    // MAC ADRES KONTROLU

    if (!mac || !*mac) {

        state.store(
            BluetoothState::WAITING_FOR_TARGET
        );

        Serial.println(
            "EEG adresi bos"
        );

        return false;
    }

    if (!parseAddress(mac)) {

        state.store(BluetoothState::ERROR);

        Serial.println(
            "Gecersiz EEG adresi"
        );

        return false;
    }

    targetChannel = channel;

    targetConfigured = true;


    // ======================================
    // AUTHENTICATION CALLBACK
    // ======================================

    serialBT.onAuthComplete([](boolean ok) {

        Serial.println(
            ok
            ? "EEG AUTH SUCCESS"
            : "EEG AUTH FAILED"
        );
    });


    // ======================================
    // ONCE BLUETOOTH ALTYAPISINI BASLAT
    // ======================================

    btMemory("BT1: Bluedroid oncesi");

    Serial.flush();

    if (
        !serialBT.begin(
            "SuddMind-EEG",
            true,
            true
        )
    ) {

        state.store(BluetoothState::ERROR);

        Serial.println(
            "Bluetooth baslatilamadi"
        );

        return false;
    }

    btMemory("BT2: Bluedroid hazir");


    // ======================================
    // NEUROSKY PIN AYARI
    // ======================================

    bool pinOK = serialBT.setPin(
        EEG_BT_PIN,
        4
    );

    Serial.println(
        pinOK
        ? "PIN OK"
        : "PIN FAILED"
    );


    // ======================================
    // EEG VERI TAMPONU
    // ======================================

    dataQueue = xQueueCreate(
        QUEUE_BYTES,
        sizeof(uint8_t)
    );

    if (!dataQueue) {

        state.store(BluetoothState::ERROR);

        Serial.println(
            "EEG kuyrugu olusturulamadi"
        );

        serialBT.end();

        return false;
    }


    // ======================================
    // FREERTOS GOREVI
    // ======================================

    if (
        xTaskCreate(
            taskEntry,
            "BluetoothTask",
            TASK_BYTES,
            this,
            1,
            &taskHandle
        ) != pdPASS
    ) {

        taskHandle = nullptr;

        vQueueDelete(dataQueue);

        dataQueue = nullptr;

        state.store(BluetoothState::ERROR);

        Serial.println(
            "Bluetooth gorevi olusturulamadi"
        );

        serialBT.end();

        return false;
    }

    btMemory("BT3: Gorev ve kuyruk hazir");

    return true;
}


// ==========================================
// FREERTOS TASK GIRISI
// ==========================================

void BluetoothManager::taskEntry(
    void* parameter
) {

    static_cast<BluetoothManager*>(
        parameter
    )->run();

    vTaskDelete(nullptr);
}


// ==========================================
// BLUETOOTH ARKA PLAN GOREVI
// ==========================================

void BluetoothManager::run() {

    for (;;) {

        state.store(
            BluetoothState::CONNECTING
        );

        Serial.println(
            "NeuroSky baglaniliyor..."
        );


        // EEG CIHAZINA BAGLAN

        if (
            serialBT.connect(
                targetAddress,
                targetChannel
            )
        ) {

            xQueueReset(dataQueue);

            connectionEpoch.fetch_add(1);

            state.store(
                BluetoothState::CONNECTED
            );

            btMemory("BT4: NeuroSky baglandi");


            // ==================================
            // EEG VERILERINI OKU
            // ==================================

            while (serialBT.connected()) {

                for (
                    int i = 0;
                    i < 256 && serialBT.available();
                    ++i
                ) {

                    int value = serialBT.read();

                    if (value < 0) {

                        break;
                    }

                    uint8_t b = uint8_t(value);

                    if (
                        xQueueSend(
                            dataQueue,
                            &b,
                            0
                        ) != pdPASS
                    ) {

                        droppedBytes.fetch_add(1);
                    }
                }

                vTaskDelay(1);
            }


            // ==================================
            // BAGLANTI KESILDI
            // ==================================

            state.store(
                BluetoothState::WAITING_RETRY
            );

            xQueueReset(dataQueue);

            connectionEpoch.fetch_add(1);

            Serial.println(
                "NeuroSky baglantisi kesildi"
            );

        } else {

            state.store(
                BluetoothState::WAITING_RETRY
            );

            Serial.println(
                "NeuroSky baglantisi kurulamadi"
            );
        }


        // YENIDEN BAGLANMA

        serialBT.disconnect();

        vTaskDelay(
            pdMS_TO_TICKS(RETRY_MS)
        );
    }
}


// ==========================================
// BLUETOOTH DURUMU
// ==========================================

BluetoothState BluetoothManager::getState() const {

    return state.load();
}


bool BluetoothManager::isConnected() const {

    return getState() ==
        BluetoothState::CONNECTED;
}


// ==========================================
// DURUM ISMI
// ==========================================

const char* BluetoothManager::getStateName() const {

    switch (getState()) {

        case BluetoothState::OFF:
            return "OFF";

        case BluetoothState::STARTING:
            return "STARTING";

        case BluetoothState::WAITING_FOR_TARGET:
            return "WAITING_FOR_TARGET";

        case BluetoothState::CONNECTING:
            return "CONNECTING";

        case BluetoothState::CONNECTED:
            return "CONNECTED";

        case BluetoothState::WAITING_RETRY:
            return "WAITING_RETRY";

        case BluetoothState::ERROR:
            return "ERROR";
    }

    return "UNKNOWN";
}


// ==========================================
// TAMPONDAKI BAYT SAYISI
// ==========================================

int BluetoothManager::available() {

    return dataQueue
        ? int(uxQueueMessagesWaiting(dataQueue))
        : 0;
}


// ==========================================
// TAMPONDAN VERI OKUMA
// ==========================================

int BluetoothManager::read() {

    uint8_t value;

    if (
        !dataQueue ||
        xQueueReceive(
            dataQueue,
            &value,
            0
        ) != pdPASS
    ) {

        return -1;
    }

    return value;
}


// ==========================================
// KAYBEDILEN BAYT SAYISI
// ==========================================

uint32_t BluetoothManager::getDroppedBytes() const {

    return droppedBytes.load();
}


// ==========================================
// BAGLANTI NESLI
// ==========================================

uint32_t BluetoothManager::getConnectionEpoch() const {

    return connectionEpoch.load();
}


// ==========================================
// BLUETOOTH DURUM RAPORU
// ==========================================

void BluetoothManager::printStatus() {

    Serial.println("------------------------");

    Serial.println("BLUETOOTH STATUS");

    Serial.print("Durum: ");
    Serial.println(getStateName());

    Serial.print("Tampondaki bayt: ");
    Serial.println(available());

    Serial.print("Kaybedilen bayt: ");
    Serial.println(getDroppedBytes());

    Serial.print("Baglanti nesli: ");
    Serial.println(getConnectionEpoch());

    if (taskHandle) {

        Serial.print("BT minimum bos stack: ");

        Serial.println(
            uxTaskGetStackHighWaterMark(
                taskHandle
            )
        );
    }

    Serial.println("------------------------");
}