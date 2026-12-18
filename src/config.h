#pragma once

#define APP_NAME "M5 MP3 Player"
#define APP_VERSION "1.0.0"

// M5Stack Cardputer / Cardputer-Adv SD Card SPI Pins
#define SD_CS_PIN   12
#define SD_SCK_PIN  40
#define SD_MISO_PIN 39
#define SD_MOSI_PIN 14

// Offline music folder on SD card
#define MUSIC_DIR "/Lagu"

// WiFi AP Captive Portal settings
#define WIFI_AP_SSID "M5-MP3-Player"
#define MDNS_HOSTNAME "m5player"

// Search & audio settings
#define MAX_SEARCH_RESULTS 8
#define MAX_TRACK_RESULTS 10
#define AUDIO_STREAM_BUFFER_SIZE 24576
#define DEFAULT_VOLUME 80
