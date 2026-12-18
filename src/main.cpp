#include <Arduino.h>
#include <M5Cardputer.h>
#include "config.h"
#include "wifi_manager.h"
#include "audio_player.h"
#include "music_search.h"
#include "web_ui.h"
#include "ui_screen.h"

void setup() {
    auto cfg = M5.config();
    cfg.internal_spk = true;
    M5Cardputer.begin(cfg, true);
    Serial.begin(115200);
    delay(200);
    Serial.printf("\n[BOOT] board=%d heap=%u\n", (int)M5.getBoard(), (unsigned)ESP.getFreeHeap());

    uiScreen.begin();
    uiScreen.showSplash("Menyiapkan Audio & SD...");
    audioPlayer.begin();
    Serial.printf("[BOOT] audio ready sd=%d tracks=%u spkEnabled=%d heap=%u\n",
                  (int)audioPlayer.isSDAvailable(), (unsigned)audioPlayer.getOfflineTracks().size(),
                  (int)M5.Speaker.isEnabled(), (unsigned)ESP.getFreeHeap());

    uiScreen.showSplash("Menghubungkan WiFi...");
    wifiMgr.begin();

    if (wifiMgr.isConnected()) {
        Serial.printf("[MAIN] WiFi IP=%s\n", wifiMgr.getIP().c_str());
        webUI.begin();
        webUI.setOnStateChange([]() {
            uiScreen.requestRedraw();
        });
        uiScreen.showSplash("WiFi OK: " + wifiMgr.getIP());
        delay(800);
    } else if (!wifiMgr.isEnabled()) {
        uiScreen.showSplash("WiFi OFF (Hemat Daya)");
        delay(600);
    } else {
        uiScreen.showSplash("WiFi siap (buka menu WiFi)");
        delay(600);
    }

    uiScreen.requestRedraw();
}

static void handleSerialCommand(String cmd) {
    cmd.trim();
    if (cmd.length() == 0) return;
    if (cmd == "status") {
        Serial.printf("[CMD] state=%d playing=%d title='%s' err='%s' mode=%d tab=%d board=%d ip=%s heap=%u\n",
                      (int)audioPlayer.getState(), (int)audioPlayer.isPlaying(),
                      audioPlayer.getCurrentTitle().c_str(), audioPlayer.getLastError().c_str(),
                      uiScreen.getMode(), uiScreen.getTab(), (int)M5.getBoard(),
                      wifiMgr.getIP().c_str(), (unsigned)ESP.getFreeHeap());
    } else if (cmd == "list") {
        const auto& tracks = audioPlayer.getOfflineTracks();
        Serial.printf("[CMD] SD=%d tracks=%u\n", (int)audioPlayer.isSDAvailable(), (unsigned)tracks.size());
        for (size_t i = 0; i < tracks.size(); ++i) {
            Serial.printf("[CMD] %u: %s (%u bytes)\n", (unsigned)i, tracks[i].name.c_str(), (unsigned)tracks[i].size);
        }
    } else if (cmd.startsWith("play ")) {
        int idx = cmd.substring(5).toInt();
        bool ok = audioPlayer.playOfflineIndex(idx);
        Serial.printf("[CMD] play %d -> %d err='%s'\n", idx, (int)ok, audioPlayer.getLastError().c_str());
    } else if (cmd.startsWith("url ")) {
        String url = cmd.substring(4);
        bool ok = audioPlayer.playURL(url, "Serial Test");
        Serial.printf("[CMD] url -> %d err='%s'\n", (int)ok, audioPlayer.getLastError().c_str());
    } else if (cmd == "stop") {
        audioPlayer.stop();
        Serial.println("[CMD] stopped");
    } else {
        Serial.printf("[CMD] unknown '%s'\n", cmd.c_str());
    }
}

volatile uint32_t g_mainIter = 0;
volatile int g_mainStage = 0;

void loop() {
    g_mainIter = g_mainIter + 1;
    static uint32_t lastHeartbeat = 0;
    static String serialLine;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n' || c == '\r') {
            handleSerialCommand(serialLine);
            serialLine = "";
        } else if (serialLine.length() < 256) {
            serialLine += c;
        }
    }
    if (millis() - lastHeartbeat > 5000) {
        lastHeartbeat = millis();
        Serial.printf("[HB] st=%d play=%d spk=%u mode=%d tab=%d wifi=%d ip=%s heap=%u\n",
                      (int)audioPlayer.getState(), (int)audioPlayer.isPlaying(),
                      (unsigned)M5.Speaker.isPlaying(0), uiScreen.getMode(), uiScreen.getTab(),
                      (int)WiFi.status(), wifiMgr.getIP().c_str(), (unsigned)ESP.getFreeHeap());
    }
    g_mainStage = 1;
    audioPlayer.loop();
    g_mainStage = 2;
    wifiMgr.loop();
    g_mainStage = 3;
    webUI.loop();
    g_mainStage = 4;
    uiScreen.loop();
    g_mainStage = 0;
}
