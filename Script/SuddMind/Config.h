#ifndef CONFIG_H
#define CONFIG_H

// ==========================================
// TFT SCREEN - SPI
// ==========================================

#define TFT_CS    13
#define TFT_DC    14
#define TFT_RST   33
#define TFT_SCK   18
#define TFT_MOSI  23
#define TFT_MISO  19


// ==========================================
// DISPLAY RESOLUTION
// ==========================================

#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  128


// ==========================================
// AUDIO - I2S
// ==========================================

#define AUDIO_BCLK  26
#define AUDIO_LRC   25
#define AUDIO_DIN   27


// ==========================================
// EEG
// ==========================================

#define EEG_FRESHNESS_MS 2500UL


// ==========================================
// SYSTEM
// ==========================================

#define SERIAL_BAUD 115200
#define DEVICE_NAME "SuddMind"

#define DISPLAY_INTERVAL_MS 1000UL
#define MQTT_INTERVAL_MS    1000UL

#endif