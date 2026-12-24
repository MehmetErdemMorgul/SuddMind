#ifndef CERTIFICATE_H
#define CERTIFICATE_H

#include <Arduino.h>

// EMQX CLOUD CA SERTIFIKASI
// EMQX Cloud panelinden indirdiginiz CA sertifikasinin tamamini
// (BEGIN ve END satirlari dahil) asagidaki blogun yerine yapistirin.

static const char MQTT_CA_CERT[] PROGMEM = R"EOF(-----BEGIN CERTIFICATE-----
EMQX_SERTIFIKANIZI_GIRIN
-----END CERTIFICATE-----
)EOF";

#endif