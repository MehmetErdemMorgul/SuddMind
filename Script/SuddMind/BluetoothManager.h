#ifndef BLUETOOTH_MANAGER_H
#define BLUETOOTH_MANAGER_H

#include <Arduino.h>
#include <BluetoothSerial.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include <atomic>


enum class BluetoothState : uint8_t {

    OFF,
    STARTING,
    WAITING_FOR_TARGET,
    CONNECTING,
    CONNECTED,
    WAITING_RETRY,
    ERROR
};


class BluetoothManager {

private:

    BluetoothSerial serialBT;

    TaskHandle_t taskHandle = nullptr;
    QueueHandle_t dataQueue = nullptr;

    uint8_t targetAddress[6] = {};
    int targetChannel = 0;

    bool targetConfigured = false;

    std::atomic<BluetoothState> state{
        BluetoothState::OFF
    };

    std::atomic<uint32_t> droppedBytes{0};

    std::atomic<uint32_t> connectionEpoch{0};

    static void taskEntry(void* parameter);

    void run();

    bool parseAddress(const char* mac);


public:

    bool begin(
        const char* mac,
        int channel = 0
    );

    bool isConnected() const;

    BluetoothState getState() const;

    const char* getStateName() const;

    int available();

    int read();

    uint32_t getDroppedBytes() const;

    uint32_t getConnectionEpoch() const;

    void printStatus();
};

#endif