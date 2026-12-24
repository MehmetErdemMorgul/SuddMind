#ifndef EEG_MANAGER_H
#define EEG_MANAGER_H

#include <Arduino.h>

#include "EEGData.h"
#include "BluetoothManager.h"


class EEGManager {

private:

    static constexpr uint8_t SYNC = 0xAA;

    static constexpr size_t MAX_PAYLOAD = 169;


    enum class ParserState {

        WAIT_SYNC_1,
        WAIT_SYNC_2,
        WAIT_LENGTH,
        READ_PAYLOAD,
        READ_CHECKSUM
    };


    ParserState parserState =
        ParserState::WAIT_SYNC_1;


    uint8_t payload[MAX_PAYLOAD] = {};

    uint8_t payloadLength = 0;
    uint8_t payloadIndex = 0;

    uint8_t checksumSum = 0;


    EEGData latestData;


    // ISTATISTIKLER

    uint32_t validPackets = 0;

    uint32_t checksumErrors = 0;

    uint32_t malformedPackets = 0;


    // BLUETOOTH AKIS KONTROLU

    uint32_t lastConnectionEpoch = 0;

    uint32_t lastDroppedBytes = 0;


    void resetParser();

    void resetStream();

    void synchronizeTransport(
        BluetoothManager& bluetooth
    );

    bool parsePayload(uint32_t timestamp);

    static uint32_t readUint24(
        const uint8_t* bytes
    );


public:

    void update(BluetoothManager& bluetooth);

    void feed(
        uint8_t byteValue,
        uint32_t timestamp
    );

    const EEGData& getData() const;

    bool hasFreshBands(
        uint32_t now,
        uint32_t maxAge = 3000
    ) const;

    void printStatus() const;

    static void runSelfTest();
};

#endif