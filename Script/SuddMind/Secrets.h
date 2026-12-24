#ifndef SECRETS_H
#define SECRETS_H

// ======================================
// WIFI AYARLARI
// ======================================

// ESP32'nin baglanacagi 2.4 GHz WiFi aginin adi
#define WIFI_SSID "WIFI_AG_ADINIZI_YAZIN"
// Bu WiFi aginin sifresi
#define WIFI_PASSWORD "WIFI_SIFRENIZI_YAZIN"


// ======================================
// NEUROSKY BLUETOOTH AYARLARI
// ======================================

// NeuroSky basliginin Bluetooth MAC adresi. Bicim: AA:BB:CC:DD:EE:FF
#define EEG_BT_ADDRESS "EEG_MAC_ADRESINI_YAZIN"
#define EEG_BT_CHANNEL 1
#define EEG_BT_PIN "0000"


// ======================================
// EMQX CLOUD MQTT AYARLARI
// ======================================

// EMQX Cloud panelindeki sunucu adresi (mqtts:// ve port olmadan)
#define MQTT_HOST "EMQX_SUNUCU_ADRESINI_YAZIN"

#define MQTT_CLOUD_PORT 8883

// EMQX Cloud'da ESP32 icin olusturulan kullanici adi
#define MQTT_USERNAME "MQTT_KULLANICI_ADINI_YAZIN"
// Bu MQTT kullanicisinin sifresi
#define MQTT_PASSWORD "MQTT_SIFRESINI_YAZIN"

#endif