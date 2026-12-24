#include "EEGManager.h"


// PARSER DURUMUNU SIFIRLA

void EEGManager::resetParser() {

    parserState = ParserState::WAIT_SYNC_1;

    payloadLength = 0;
    payloadIndex = 0;

    checksumSum = 0;
}


// VERI AKISINI SIFIRLA

void EEGManager::resetStream() {

    resetParser();

    latestData = EEGData{};
}


// 24 BIT BIG ENDIAN DEGER OKUMA

uint32_t EEGManager::readUint24(
    const uint8_t* bytes
) {

    return
        ((uint32_t)bytes[0] << 16) |
        ((uint32_t)bytes[1] << 8) |
        (uint32_t)bytes[2];
}


// BLUETOOTH AKIS DEGISIKLIGI KONTROLU

void EEGManager::synchronizeTransport(
    BluetoothManager& bluetooth
) {

    uint32_t epoch =
        bluetooth.getConnectionEpoch();

    uint32_t dropped =
        bluetooth.getDroppedBytes();


    if (
        epoch == lastConnectionEpoch &&
        dropped == lastDroppedBytes
    ) {

        return;
    }

    bool dataLost =
        dropped != lastDroppedBytes;

    lastConnectionEpoch = epoch;
    lastDroppedBytes = dropped;

    resetStream();


    // Tampon tasmasinda eski veriyi at

    if (dataLost) {

        int pending = bluetooth.available();

        for (int i = 0; i < pending; i++) {

            bluetooth.read();
        }
    }
}


// BLUETOOTH VERILERINI OKU

void EEGManager::update(
    BluetoothManager& bluetooth
) {

    synchronizeTransport(bluetooth);

    if (!bluetooth.isConnected()) {
        return;
    }


    // Ana donguyu bloke etmemek icin sinir

    int processed = 0;

    while (
        bluetooth.available() &&
        processed < 2048
    ) {

        int value = bluetooth.read();

        if (value < 0) {
            break;
        }

        feed(
            static_cast<uint8_t>(value),
            millis()
        );

        processed++;
    }


    // Okuma sirasinda baglanti degismis olabilir

    synchronizeTransport(bluetooth);

    if (!bluetooth.isConnected()) {

        resetStream();
    }
}


// THINKGEAR PAKET PARSER

void EEGManager::feed(

    uint8_t byteValue,

    uint32_t timestamp

) {

    switch (parserState) {


        // ILK SYNC BAYTI

        case ParserState::WAIT_SYNC_1:

            if (byteValue == SYNC) {

                parserState =
                    ParserState::WAIT_SYNC_2;
            }

            break;


        // IKINCI SYNC BAYTI

        case ParserState::WAIT_SYNC_2:

            if (byteValue == SYNC) {

                parserState =
                    ParserState::WAIT_LENGTH;

            } else {

                resetParser();
            }

            break;


        // PAKET UZUNLUGU

        case ParserState::WAIT_LENGTH:

            // Fazladan SYNC bayti gelebilir

            if (byteValue == SYNC) {
                break;
            }

            if (byteValue > MAX_PAYLOAD) {

                malformedPackets++;

                resetParser();

                break;
            }

            payloadLength = byteValue;

            payloadIndex = 0;

            checksumSum = 0;


            if (payloadLength == 0) {

                parserState =
                    ParserState::READ_CHECKSUM;

            } else {

                parserState =
                    ParserState::READ_PAYLOAD;
            }

            break;


        // PAYLOAD OKUMA

        case ParserState::READ_PAYLOAD:

            payload[payloadIndex++] = byteValue;

            checksumSum += byteValue;

            if (payloadIndex >= payloadLength) {

                parserState =
                    ParserState::READ_CHECKSUM;
            }

            break;


        // CHECKSUM DOGRULAMA

        case ParserState::READ_CHECKSUM: {

            uint8_t expectedChecksum =
                static_cast<uint8_t>(
                    ~checksumSum
                );

            if (byteValue == expectedChecksum) {

                if (parsePayload(timestamp)) {

                    validPackets++;

                } else {

                    malformedPackets++;
                }

                resetParser();

            } else {

                checksumErrors++;

                resetParser();


                // Yeniden senkronizasyon

                if (byteValue == SYNC) {

                    parserState =
                        ParserState::WAIT_SYNC_2;
                }
            }

            break;
        }
    }
}


// PAYLOAD COZUMLEME

bool EEGManager::parsePayload(
    uint32_t timestamp
) {

    size_t index = 0;


    // Paket tamamen dogrulanmadan
    // asil veriyi degistirme

    EEGData next = latestData;


    while (index < payloadLength) {

        uint8_t extendedLevel = 0;


        // EXCODE kontrolu

        while (
            index < payloadLength &&
            payload[index] == 0x55
        ) {

            extendedLevel++;
            index++;
        }

        if (index >= payloadLength) {
            return false;
        }


        uint8_t code = payload[index++];

        size_t valueLength = 1;


        // Cok baytli veri

        if (code >= 0x80) {

            if (index >= payloadLength) {
                return false;
            }

            valueLength = payload[index++];
        }


        // Paket siniri kontrolu

        if (
            index + valueLength >
            payloadLength
        ) {

            return false;
        }

        const uint8_t* value =
            &payload[index];


        // Yalnizca standart kod seviyesi

        if (extendedLevel == 0) {

            switch (code) {


                // SIGNAL QUALITY

                case 0x02:

                    next.poorSignal = value[0];

                    next.hasSignalQuality = true;

                    next.signalTimestamp =
                        timestamp;

                    break;


                // ATTENTION

                case 0x04:

                    if (value[0] > 100) {
                        return false;
                    }

                    next.attention = value[0];

                    next.hasAttention = true;

                    next.attentionTimestamp =
                        timestamp;

                    break;


                // MEDITATION

                case 0x05:

                    if (value[0] > 100) {
                        return false;
                    }

                    next.meditation = value[0];

                    next.hasMeditation = true;

                    next.meditationTimestamp =
                        timestamp;

                    break;


                // HAM EEG - 16 BIT SIGNED

                case 0x80: {

                    if (valueLength != 2) {
                        return false;
                    }

                    uint16_t rawBits =

                        ((uint16_t)value[0] << 8) |
                        (uint16_t)value[1];

                    int32_t signedValue =

                        rawBits >= 0x8000

                        ? (int32_t)rawBits - 65536

                        : (int32_t)rawBits;

                    next.rawEEG =
                        static_cast<int16_t>(
                            signedValue
                        );

                    next.hasRaw = true;

                    next.rawTimestamp = timestamp;

                    next.rawSequence++;

                    break;
                }


                // SEKIZ EEG BANDI

                case 0x83:

                    if (valueLength != 24) {
                        return false;
                    }

                    next.bands.delta =
                        readUint24(value + 0);

                    next.bands.theta =
                        readUint24(value + 3);

                    next.bands.lowAlpha =
                        readUint24(value + 6);

                    next.bands.highAlpha =
                        readUint24(value + 9);

                    next.bands.lowBeta =
                        readUint24(value + 12);

                    next.bands.highBeta =
                        readUint24(value + 15);

                    next.bands.lowGamma =
                        readUint24(value + 18);

                    next.bands.midGamma =
                        readUint24(value + 21);

                    next.hasBands = true;

                    next.bandsTimestamp =
                        timestamp;

                    next.bandsSequence++;

                    break;


                // Bilinmeyen kodlari atla

                default:
                    break;
            }
        }

        index += valueLength;
    }


    // Paket yapisi tamamen dogrulandi

    latestData = next;

    return true;
}


// SON EEG VERISI

const EEGData& EEGManager::getData() const {

    return latestData;
}


// GUNCEL EEG BANDI KONTROLU

bool EEGManager::hasFreshBands(

    uint32_t now,

    uint32_t maxAge

) const {

    return

        latestData.hasBands &&

        (now - latestData.bandsTimestamp <= maxAge);
}


// SERI MONITOR EEG RAPORU

void EEGManager::printStatus() const {

    Serial.println("======================");
    Serial.println("EEG STATUS");


    Serial.print("Valid packets: ");
    Serial.println(validPackets);

    Serial.print("Checksum errors: ");
    Serial.println(checksumErrors);

    Serial.print("Malformed packets: ");
    Serial.println(malformedPackets);


    if (latestData.hasSignalQuality) {

        Serial.print("Poor signal: ");
        Serial.println(latestData.poorSignal);

    } else {

        Serial.println("Poor signal: N/A");
    }


    if (latestData.hasAttention) {

        Serial.print("Attention: ");
        Serial.println(latestData.attention);
    }


    if (latestData.hasMeditation) {

        Serial.print("Meditation: ");
        Serial.println(latestData.meditation);
    }


    if (latestData.hasBands) {

        Serial.print("Delta: ");
        Serial.println(latestData.bands.delta);

        Serial.print("Theta: ");
        Serial.println(latestData.bands.theta);

        Serial.print("Low Alpha: ");
        Serial.println(latestData.bands.lowAlpha);

        Serial.print("High Alpha: ");
        Serial.println(latestData.bands.highAlpha);

        Serial.print("Low Beta: ");
        Serial.println(latestData.bands.lowBeta);

        Serial.print("High Beta: ");
        Serial.println(latestData.bands.highBeta);

        Serial.print("Low Gamma: ");
        Serial.println(latestData.bands.lowGamma);

        Serial.print("Mid Gamma: ");
        Serial.println(latestData.bands.midGamma);

        Serial.print("Fresh bands: ");
        Serial.println(
            hasFreshBands(millis()) ? "YES" : "NO"
        );

    } else {

        Serial.println("EEG bands: N/A");
    }


    if (latestData.hasRaw) {

        Serial.print("Last Raw EEG: ");
        Serial.println(latestData.rawEEG);

        Serial.print("Raw samples: ");
        Serial.println(latestData.rawSequence);
    }

    Serial.println("======================");
}


// SENTETIK PAKET TESTI

void EEGManager::runSelfTest() {

    Serial.println("EEG PARSER SELF TEST");

    // Gercek EEG verisinden bagimsiz
    // gecici test nesnesi

    EEGManager test;


    // Gecerli sentetik paket

    const uint8_t validPacket[] = {

        0xAA, 0xAA, 0x20,

        0x02, 0x00,
        0x04, 0x3C,
        0x05, 0x32,

        0x83, 0x18,

        0x00, 0x03, 0xE8,
        0x00, 0x07, 0xD0,
        0x00, 0x0B, 0xB8,
        0x00, 0x0F, 0xA0,
        0x00, 0x13, 0x88,
        0x00, 0x17, 0x70,
        0x00, 0x1B, 0x58,
        0x00, 0x1F, 0x40,

        0xC3
    };


    for (uint8_t value : validPacket) {

        test.feed(value, millis());
    }


    const EEGData& data = test.getData();

    bool bandsOK =

        test.validPackets == 1 &&

        data.hasBands &&

        data.bands.delta == 1000 &&
        data.bands.theta == 2000 &&
        data.bands.lowAlpha == 3000 &&
        data.bands.highAlpha == 4000 &&
        data.bands.lowBeta == 5000 &&
        data.bands.highBeta == 6000 &&
        data.bands.lowGamma == 7000 &&
        data.bands.midGamma == 8000 &&

        data.hasSignalQuality &&
        data.poorSignal == 0 &&

        data.hasAttention &&
        data.attention == 60 &&

        data.hasMeditation &&
        data.meditation == 50;


    Serial.print("EEG bands test: ");
    Serial.println(bandsOK ? "PASS" : "FAIL");


    // Negatif ham EEG ornegi: -100

    const uint8_t rawPacket[] = {

        0xAA, 0xAA, 0x04,

        0x80, 0x02, 0xFF, 0x9C,

        0xE2
    };


    for (uint8_t value : rawPacket) {

        test.feed(value, millis());
    }


    bool rawOK =

        data.hasRaw &&
        data.rawEEG == -100 &&
        data.rawSequence == 1;


    Serial.print("Raw EEG test: ");
    Serial.println(rawOK ? "PASS" : "FAIL");


    // Hatali checksum testi

    for (size_t i = 0; i < sizeof(validPacket); i++) {

        uint8_t value = validPacket[i];

        if (i == sizeof(validPacket) - 1) {

            value ^= 0x01;
        }

        test.feed(value, millis());
    }


    bool checksumOK =

        test.checksumErrors == 1 &&
        data.bandsSequence == 1;


    Serial.print("Checksum rejection: ");
    Serial.println(checksumOK ? "PASS" : "FAIL");


    // Gecerli checksum fakat bozuk payload

    const uint8_t malformedPacket[] = {

        0xAA, 0xAA, 0x05,

        0x02, 0x64,

        0x83, 0x18, 0x00,

        0xFE
    };


    for (uint8_t value : malformedPacket) {

        test.feed(value, millis());
    }


    bool malformedOK =

        test.malformedPackets == 1 &&
        data.poorSignal == 0;


    Serial.print("Malformed payload rejection: ");
    Serial.println(malformedOK ? "PASS" : "FAIL");


    test.printStatus();


    bool allOK =

        bandsOK &&
        rawOK &&
        checksumOK &&
        malformedOK;


    Serial.println(

        allOK

        ? "EEG SELF TEST: PASS"

        : "EEG SELF TEST: FAIL"
    );
}