#include "ui_screen.h"
#include "config.h"
#include "wifi_manager.h"
#include "audio_player.h"
#include "music_search.h"
#include "web_ui.h"
#include "pixel_pets.h"
#include "block_rush.h"

#include <M5Cardputer.h>

UIScreen uiScreen;

// Colors (RGB565) - Horizontal 240x135 Cardputer display
static constexpr uint16_t COL_BG      = 0x0882;
static constexpr uint16_t COL_CARD    = 0x10E4;
static constexpr uint16_t COL_ACCENT  = 0x3DFD;
static constexpr uint16_t COL_PINK    = 0xF9B2;
static constexpr uint16_t COL_GREEN   = 0x2668;
static constexpr uint16_t COL_RED     = 0xE208;
static constexpr uint16_t COL_YELLOW  = 0xFEA0;
static constexpr uint16_t COL_MUTED   = 0x8430;
static constexpr uint16_t COL_WHITE   = 0xFFFF;
static constexpr uint16_t COL_TAB_BG  = 0x0841;

struct AppEntry {
    const char* name;
    uint16_t color;
    ScreenMode target;
};

static constexpr int APP_COUNT = 4;
static const AppEntry APPS[APP_COUNT] = {
    {"MP3 Player", COL_ACCENT, ScreenMode::MP3_APP},
    {"Block Rush", 0xFC62,     ScreenMode::BLOCK_RUSH_APP},
    {"WiFi & Web", COL_GREEN,  ScreenMode::WIFI_APP},
    {"System",     COL_YELLOW, ScreenMode::SYSINFO_APP}
};

static String truncStr(const String& s, size_t maxLen) {
    if (s.length() <= maxLen) return s;
    return s.substring(0, maxLen - 2) + "..";
}

void UIScreen::sfxMove() {
    if (!audioPlayer.isPlaying()) {
        M5Cardputer.Speaker.tone(1300, 18, 1);
    }
}

void UIScreen::sfxSelect() {
    if (!audioPlayer.isPlaying()) {
        M5Cardputer.Speaker.tone(1400, 28, 1);
        delay(30);
        M5Cardputer.Speaker.tone(1850, 35, 1);
    }
}

void UIScreen::sfxBack() {
    if (!audioPlayer.isPlaying()) {
        M5Cardputer.Speaker.tone(850, 30, 1);
    }
}

void UIScreen::ensureHorizontal() {
    M5Cardputer.Display.setRotation(_rotation);
    if (M5Cardputer.Display.width() < M5Cardputer.Display.height()) {
        _rotation = (_rotation == 1 || _rotation == 3) ? 0 : 1;
        M5Cardputer.Display.setRotation(_rotation);
    }
}

void UIScreen::begin() {
    _rotation = 1;
    ensureHorizontal();
    M5Cardputer.Display.setBrightness(200);
    M5Cardputer.Display.fillScreen(COL_BG);
    _dirty = true;
}

void UIScreen::requestRedraw() {
    _dirty = true;
}

void UIScreen::showSplash(const String& msg) {
    M5Cardputer.Display.fillScreen(COL_BG);
    drawPixelCat(14, 42, 2, CatPose::SIT);
    M5Cardputer.Display.setTextColor(0xFC62, COL_BG);
    M5Cardputer.Display.setTextDatum(ML_DATUM);
    M5Cardputer.Display.setTextSize(2);
    M5Cardputer.Display.drawString("M5 DECK", 64, 52);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_BG);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.drawString(truncStr(msg, 26), 64, 74);
}

void UIScreen::loop() {
    M5Cardputer.update();

    // Physical top button (BtnA / G0) acts as universal Back button
    if (M5Cardputer.BtnA.wasPressed()) {
        handleBackButton();
    }

    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
        handleKeyboard();
    }

    // Animation tick for Welcome chase & MP3 Player cat/dog
    uint32_t animInterval = (_mode == ScreenMode::WELCOME) ? 180
                          : ((_mode == ScreenMode::MP3_APP && audioPlayer.isPlaying()) ? 320 : 600);
    if (millis() - _lastAnimTick > animInterval) {
        _lastAnimTick = millis();
        _animFrame = !_animFrame;
        if (!_dirty) {
            updateAnimationOnly();
        }
    }

    if (_mode != ScreenMode::WELCOME && millis() - _lastHeaderUpdate > 3000) {
        _lastHeaderUpdate = millis();
        if (_selectedResult < 0) {
            drawHeader();
        }
    }

    if (_dirty) {
        _dirty = false;
        draw();
    }
}

void UIScreen::updateAnimationOnly() {
    static uint16_t tickCount = 0;
    tickCount++;

    if (_mode == ScreenMode::WELCOME) {
        // Cycle: Grooming + Purring (ticks 0..17) -> Cat chasing Dog (ticks 18..43)
        int cycle = tickCount % 44;

        M5Cardputer.Display.startWrite();
        M5Cardputer.Display.fillRect(0, 56, 240, 44, COL_BG);
        M5Cardputer.Display.drawFastHLine(12, 96, 216, 0x2965);

        if (cycle < 18) {
            // Opening idle grooming + purring animation!
            bool groomStep = (cycle % 2 == 0);
            drawPixelCat(96, 58, 2, groomStep ? CatPose::GROOM_1 : CatPose::GROOM_2, true);

            // Floating hearts + "Purrr~"
            int hy = groomStep ? 62 : 58;
            drawPixelHeart(140, hy, 2, 0xFB32);
            if (!groomStep) drawPixelHeart(76, 66, 1, 0xE9E6);

            M5Cardputer.Display.setTextDatum(ML_DATUM);
            M5Cardputer.Display.setTextSize(1);
            M5Cardputer.Display.setTextColor(0xFB32, COL_BG);
            M5Cardputer.Display.drawString(groomStep ? "Purrr~" : "Purrrr~", 154, 68);

            // Audible soft cat purr trill (290-360 Hz sweet spot for micro-speaker)
            if (cycle % 3 == 0 && !audioPlayer.isPlaying()) {
                M5Cardputer.Speaker.tone(300, 32, 1);
                delay(28);
                M5Cardputer.Speaker.tone(355, 36, 1);
                delay(28);
                M5Cardputer.Speaker.tone(285, 34, 1);
            }
        } else {
            // Playful Cat chasing Dog across the strip!
            int phase = cycle - 18;
            int catX = 16 + phase * 7;
            int dogX = catX + 46;
            if (dogX > 205) dogX -= 195;

            drawPixelDog(dogX, 70, 2, _animFrame ? DogPose::RUN_1 : DogPose::RUN_2, true);
            if (catX <= 198) {
                drawPixelCat(catX, 60, 2, _animFrame ? CatPose::CHASE_1 : CatPose::CHASE_2, false);
            }
        }

        if (tickCount % 3 == 0) {
            bool blinkOn = ((tickCount / 3) % 2 == 0);
            M5Cardputer.Display.fillRect(50, 104, 140, 20, COL_BG);
            M5Cardputer.Display.setTextDatum(MC_DATUM);
            M5Cardputer.Display.setTextSize(1);
            if (blinkOn) {
                M5Cardputer.Display.fillRoundRect(54, 104, 132, 18, 5, 0xFC62);
                M5Cardputer.Display.setTextColor(COL_BG, 0xFC62);
                M5Cardputer.Display.drawString("PRESS ANY KEY", 120, 113);
            } else {
                M5Cardputer.Display.drawRoundRect(54, 104, 132, 18, 5, 0xFC62);
                M5Cardputer.Display.setTextColor(0xFC62, COL_BG);
                M5Cardputer.Display.drawString("PRESS ANY KEY", 120, 113);
            }
        }
        M5Cardputer.Display.endWrite();
        return;
    }

    if (_mode == ScreenMode::MP3_APP && _tab == UITab::PLAYER && _selectedResult < 0) {
        bool playing = audioPlayer.isPlaying();
        M5Cardputer.Display.startWrite();
        M5Cardputer.Display.fillRect(6, 22, 58, 66, COL_BG);
        if (playing) {
            drawPixelCat(12, _animFrame ? 28 : 31, 2, CatPose::SIT, true);
            drawPixelDog(6, _animFrame ? 66 : 64, 1, _animFrame ? DogPose::RUN_1 : DogPose::RUN_2, true);
            M5Cardputer.Display.setTextDatum(MC_DATUM);
            M5Cardputer.Display.setTextSize(1);
            M5Cardputer.Display.setTextColor(0xFC62, COL_BG);
            M5Cardputer.Display.drawString(_animFrame ? "♪" : "♫", 56, _animFrame ? 26 : 30);
        } else {
            CatPose pose = (tickCount % 6 == 0) ? CatPose::SIT_BLINK : CatPose::SIT;
            drawPixelCat(12, 32, 2, pose, true);
        }
        M5Cardputer.Display.endWrite();
    }
}

void UIScreen::handleBackButton() {
    sfxBack();
    if (_mode == ScreenMode::MP3_APP) {
        if (_selectedResult >= 0) {
            _selectedResult = -1;
            _dirty = true;
            return;
        }
        if (_tab == UITab::SEARCH && _typingSearch) {
            _typingSearch = false;
            _dirty = true;
            return;
        }
        _mode = ScreenMode::LAUNCHER;
        _dirty = true;
        return;
    }
    if (_mode == ScreenMode::WIFI_APP) {
        if (_wifiSub == WifiSubState::ENTER_PASS) {
            _wifiSub = WifiSubState::SCAN_LIST;
            _dirty = true;
            return;
        }
        if (_wifiSub == WifiSubState::SCAN_LIST) {
            _wifiSub = WifiSubState::INFO;
            _dirty = true;
            return;
        }
        _mode = ScreenMode::LAUNCHER;
        _dirty = true;
        return;
    }
    if (_mode == ScreenMode::SYSINFO_APP || _mode == ScreenMode::BLOCK_RUSH_APP) {
        _mode = ScreenMode::LAUNCHER;
        _dirty = true;
        return;
    }
    if (_mode == ScreenMode::LAUNCHER) {
        _mode = ScreenMode::WELCOME;
        _dirty = true;
    }
}

void UIScreen::draw() {
    M5Cardputer.Display.fillScreen(COL_BG);

    if (_mode == ScreenMode::WELCOME) {
        drawWelcomeScreen();
        return;
    }

    drawHeader();

    switch (_mode) {
        case ScreenMode::LAUNCHER:
            drawLauncherScreen();
            break;
        case ScreenMode::MP3_APP:
            switch (_tab) {
                case UITab::PLAYER:  drawPlayerTab();  break;
                case UITab::SEARCH:  drawSearchTab();  break;
                case UITab::OFFLINE: drawOfflineTab(); break;
                case UITab::WIFI:    drawWifiTab();    break;
            }
            drawTabs();
            if (_selectedResult >= 0) {
                drawResultModal();
            }
            break;
        case ScreenMode::BLOCK_RUSH_APP:
            blockRush.draw();
            break;
        case ScreenMode::WIFI_APP:
            drawWifiApp();
            break;
        case ScreenMode::SYSINFO_APP:
            drawSysInfoApp();
            break;
        default:
            break;
    }
}

void UIScreen::drawHeader() {
    M5Cardputer.Display.fillRect(0, 0, 240, 16, COL_TAB_BG);
    M5Cardputer.Display.setTextDatum(ML_DATUM);
    M5Cardputer.Display.setTextSize(1);

    if (!wifiMgr.isEnabled()) {
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_TAB_BG);
        M5Cardputer.Display.drawString("WiFi: OFF", 4, 8);
    } else if (wifiMgr.isAPMode()) {
        M5Cardputer.Display.setTextColor(COL_RED, COL_TAB_BG);
        M5Cardputer.Display.drawString("AP: " + wifiMgr.getAPSSID(), 4, 8);
    } else if (wifiMgr.isConnected()) {
        M5Cardputer.Display.setTextColor(COL_GREEN, COL_TAB_BG);
        M5Cardputer.Display.drawString(wifiMgr.getIP(), 4, 8);
    } else {
        M5Cardputer.Display.setTextColor(COL_YELLOW, COL_TAB_BG);
        M5Cardputer.Display.drawString("WiFi: Belum konek", 4, 8);
    }

    int bat = M5Cardputer.Power.getBatteryLevel();
    M5Cardputer.Display.setTextDatum(MR_DATUM);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_TAB_BG);
    M5Cardputer.Display.drawString("BAT " + String(bat) + "%", 236, 8);
}

void UIScreen::drawWelcomeScreen() {
    M5Cardputer.Display.fillRect(0, 0, 240, 2, 0xFC62);
    M5Cardputer.Display.fillRect(0, 133, 240, 2, COL_ACCENT);

    // Clean top title & status
    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextSize(2);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_BG);
    M5Cardputer.Display.drawString("M5 DECK", 120, 22);

    M5Cardputer.Display.setTextSize(1);
    String netInfo = !wifiMgr.isEnabled() ? "WiFi OFF"
                   : (wifiMgr.isConnected() ? wifiMgr.getIP() : "WiFi Siap Setup");
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    M5Cardputer.Display.drawString(netInfo + "  |  BAT " + String(M5Cardputer.Power.getBatteryLevel()) + "%", 120, 42);

    // Opening frame: Cat grooming itself & purring happily!
    M5Cardputer.Display.drawFastHLine(12, 96, 216, 0x2965);
    drawPixelCat(96, 58, 2, CatPose::GROOM_1, true);
    drawPixelHeart(140, 62, 2, 0xFB32);
    M5Cardputer.Display.setTextDatum(ML_DATUM);
    M5Cardputer.Display.setTextColor(0xFB32, COL_BG);
    M5Cardputer.Display.drawString("Purrr~", 154, 68);

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.fillRoundRect(54, 104, 132, 18, 5, 0xFC62);
    M5Cardputer.Display.setTextColor(COL_BG, 0xFC62);
    M5Cardputer.Display.drawString("PRESS ANY KEY", 120, 113);
}

void UIScreen::drawAppIcon(int cx, int cy, int appIdx, bool selected) {
    uint16_t col = APPS[appIdx].color;
    int r = selected ? 18 : 14;

    if (appIdx == 0) {
        M5Cardputer.Display.fillCircle(cx, cy, r, col);
        M5Cardputer.Display.fillCircle(cx - 4, cy + 5, 4, COL_BG);
        M5Cardputer.Display.fillCircle(cx + 5, cy + 3, 4, COL_BG);
        M5Cardputer.Display.fillRect(cx - 2, cy - 8, 3, 13, COL_BG);
        M5Cardputer.Display.fillRect(cx + 7, cy - 10, 3, 13, COL_BG);
        M5Cardputer.Display.fillRect(cx - 2, cy - 10, 12, 3, COL_BG);
    } else if (appIdx == 1) {
        // Block Rush: colorful mini blocks icon
        M5Cardputer.Display.fillRoundRect(cx - r, cy - r, r * 2, r * 2, 6, col);
        int b = selected ? 7 : 5;
        M5Cardputer.Display.fillRect(cx - b - 1, cy - b - 1, b, b, COL_BG);
        M5Cardputer.Display.fillRect(cx + 1,     cy - b - 1, b, b, 0xFFFF);
        M5Cardputer.Display.fillRect(cx - b - 1, cy + 1,     b, b, 0x2668);
        M5Cardputer.Display.fillRect(cx + 1,     cy + 1,     b, b, COL_BG);
    } else if (appIdx == 2) {
        M5Cardputer.Display.fillCircle(cx, cy, r, col);
        M5Cardputer.Display.fillCircle(cx, cy + 6, 3, COL_BG);
        M5Cardputer.Display.drawArc(cx, cy + 6, 7, 9, 225, 315, COL_BG);
        M5Cardputer.Display.drawArc(cx, cy + 6, 12, 14, 225, 315, COL_BG);
    } else {
        M5Cardputer.Display.fillRoundRect(cx - r, cy - r, r * 2, r * 2, 6, col);
        M5Cardputer.Display.fillRect(cx - 7, cy - 7, 14, 14, COL_BG);
        M5Cardputer.Display.fillRect(cx - 3, cy - 3, 6, 6, col);
    }
}

void UIScreen::drawLauncherScreen() {
    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextSize(1);

    M5Cardputer.Display.drawFastHLine(12, 98, 216, 0x2124);
    drawPixelCat(24, 56, 2, CatPose::PUSH, false);
    drawPixelDog(6, 78, 1, DogPose::SIT, true);

    drawAppIcon(122, 62, _launcherCursor, true);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_BG);
    M5Cardputer.Display.drawString(APPS[_launcherCursor].name, 122, 90);

    if (_launcherCursor + 1 < APP_COUNT) {
        int nextIdx = _launcherCursor + 1;
        drawAppIcon(198, 66, nextIdx, false);
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
        M5Cardputer.Display.drawString(APPS[nextIdx].name, 198, 90);
    }

    for (int i = 0; i < APP_COUNT; ++i) {
        int dx = 104 + i * 11;
        M5Cardputer.Display.fillCircle(dx, 108, (i == _launcherCursor) ? 3 : 2,
                                      (i == _launcherCursor) ? APPS[i].color : COL_MUTED);
    }

    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    M5Cardputer.Display.drawString("[, /] Geser  [Enter] Buka  [Btn] Awal", 120, 124);
}

void UIScreen::playRunTransition(ScreenMode target) {
    sfxSelect();
    for (int step = 0; step <= 11; ++step) {
        int dogX = 48 + step * 18;
        int catX = dogX - 44;
        M5Cardputer.Display.fillRect(0, 16, dogX + 24, 119, COL_BG);
        drawPixelDog(dogX, 62, 2, (step % 2 == 0) ? DogPose::RUN_1 : DogPose::RUN_2, true);
        if (catX >= -20) {
            drawPixelCat(catX, 52, 2, (step % 2 == 0) ? CatPose::CHASE_1 : CatPose::CHASE_2, false);
        }
        delay(26);
    }
    _mode = target;
    _dirty = true;
}

void UIScreen::drawWifiApp() {
    if (_wifiSub == WifiSubState::INFO) {
        M5Cardputer.Display.fillRoundRect(6, 20, 228, 72, 6, COL_CARD);
        M5Cardputer.Display.setTextDatum(TL_DATUM);
        M5Cardputer.Display.setTextSize(1);

        M5Cardputer.Display.setTextColor(wifiMgr.isEnabled() ? COL_GREEN : COL_RED, COL_CARD);
        M5Cardputer.Display.drawString(wifiMgr.isEnabled() ? "Status : WiFi ON" : "Status : WiFi OFF (Hemat Daya)", 12, 26);

        M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
        if (!wifiMgr.isEnabled()) {
            M5Cardputer.Display.drawString("Tekan [T] untuk menyalakan WiFi", 12, 46);
        } else if (wifiMgr.isAPMode()) {
            M5Cardputer.Display.drawString("Mode AP: " + wifiMgr.getAPSSID(), 12, 42);
            M5Cardputer.Display.drawString("Buka HP: http://192.168.4.1", 12, 56);
        } else if (wifiMgr.isConnected()) {
            M5Cardputer.Display.drawString("SSID   : " + truncStr(wifiMgr.getSSID(), 24), 12, 42);
            M5Cardputer.Display.drawString("Web UI : http://" + wifiMgr.getIP(), 12, 56);
            M5Cardputer.Display.drawString("mDNS   : http://m5player.local", 12, 70);
        } else {
            M5Cardputer.Display.drawString("Belum tersambung ke WiFi.", 12, 44);
            M5Cardputer.Display.drawString("Tekan [S] untuk cari WiFi sekitar", 12, 60);
        }

        M5Cardputer.Display.setTextDatum(MC_DATUM);
        M5Cardputer.Display.setTextColor(COL_ACCENT, COL_BG);
        M5Cardputer.Display.drawString("[T] On/Off   [S] Cari WiFi   [A] Mode AP", 120, 104);
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
        M5Cardputer.Display.drawString("[Btn Atas / Esc] Kembali ke Menu", 120, 122);
        return;
    }

    if (_wifiSub == WifiSubState::SCAN_LIST) {
        M5Cardputer.Display.setTextDatum(ML_DATUM);
        M5Cardputer.Display.setTextColor(COL_ACCENT, COL_BG);
        M5Cardputer.Display.drawString("Pilih WiFi (" + String(_wifiList.size()) + "):", 8, 24);

        if (_wifiList.empty()) {
            M5Cardputer.Display.setTextDatum(MC_DATUM);
            M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
            M5Cardputer.Display.drawString("Tidak ada WiFi ditemukan", 120, 68);
        } else {
            int page = _wifiCursor / 3;
            int startIdx = page * 3;
            for (int i = 0; i < 3; ++i) {
                int idx = startIdx + i;
                if (idx >= (int)_wifiList.size()) break;
                int ry = 34 + i * 24;
                bool sel = (idx == _wifiCursor);
                uint16_t bg = sel ? 0x1A4B : COL_CARD;
                M5Cardputer.Display.fillRoundRect(6, ry, 228, 21, 4, bg);
                if (sel) M5Cardputer.Display.drawRoundRect(6, ry, 228, 21, 4, COL_ACCENT);
                M5Cardputer.Display.setTextDatum(ML_DATUM);
                M5Cardputer.Display.setTextColor(COL_WHITE, bg);
                String label = truncStr(_wifiList[idx].ssid, 23) + " (" + String(_wifiList[idx].rssi) + ")";
                M5Cardputer.Display.drawString(label, 10, ry + 10);
            }
        }
        M5Cardputer.Display.setTextDatum(MC_DATUM);
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
        M5Cardputer.Display.drawString("[;/.]Pilih  [Enter]Sambung  [Btn]Batal", 120, 122);
        return;
    }

    // ENTER_PASS
    String targetSsid = (_wifiCursor >= 0 && _wifiCursor < (int)_wifiList.size())
                        ? _wifiList[_wifiCursor].ssid : "";
    M5Cardputer.Display.fillRoundRect(10, 24, 220, 74, 6, COL_CARD);
    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextColor(COL_ACCENT, COL_CARD);
    M5Cardputer.Display.drawString("Sambung ke: " + truncStr(targetSsid, 20), 18, 32);
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_CARD);
    M5Cardputer.Display.drawString("Ketik Password (kosong = open):", 18, 48);

    M5Cardputer.Display.fillRoundRect(18, 64, 204, 22, 4, COL_BG);
    M5Cardputer.Display.drawRoundRect(18, 64, 204, 22, 4, COL_GREEN);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_BG);
    M5Cardputer.Display.drawString(truncStr(_wifiPassInput + "_", 28), 24, 71);

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    M5Cardputer.Display.drawString("[Enter] Hubungkan   [Btn Atas] Batal", 120, 122);
}

void UIScreen::drawSysInfoApp() {
    M5Cardputer.Display.fillRoundRect(6, 20, 228, 90, 6, COL_CARD);
    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COL_YELLOW, COL_CARD);
    M5Cardputer.Display.drawString("System Information", 12, 26);

    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
    M5Cardputer.Display.drawString("Board : M5Stack Cardputer-Adv", 12, 42);
    M5Cardputer.Display.drawString("Chip  : ESP32-S3 @ " + String(ESP.getCpuFreqMHz()) + " MHz", 12, 56);
    M5Cardputer.Display.drawString("RAM   : Free " + String(ESP.getFreeHeap() / 1024) + " KB", 12, 70);

    String sdText = audioPlayer.isSDAvailable()
        ? ("SD    : exFAT/FAT OK (" + String((unsigned long)audioPlayer.getSDFreeMB()) + " MB free)")
        : "SD    : Tidak terdeteksi";
    M5Cardputer.Display.drawString(sdText, 12, 84);
    M5Cardputer.Display.drawString("WiFi  : " + String(wifiMgr.isEnabled() ? "ON" : "OFF"), 12, 98);

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    M5Cardputer.Display.drawString("[Btn Atas / Esc] Kembali ke Menu", 120, 124);
}

void UIScreen::drawTabs() {
    const char* labels[4] = {"1:Play", "2:Cari", "3:SD", "4:WiFi"};
    M5Cardputer.Display.fillRect(0, 117, 240, 18, COL_TAB_BG);
    for (int i = 0; i < 4; ++i) {
        int x = i * 60;
        bool active = ((int)_tab == i);
        if (active) {
            M5Cardputer.Display.fillRect(x + 1, 118, 58, 16, COL_ACCENT);
            M5Cardputer.Display.setTextColor(COL_BG, COL_ACCENT);
        } else {
            M5Cardputer.Display.setTextColor(COL_MUTED, COL_TAB_BG);
        }
        M5Cardputer.Display.setTextDatum(MC_DATUM);
        M5Cardputer.Display.setTextSize(1);
        M5Cardputer.Display.drawString(labels[i], x + 30, 126);
    }
}

void UIScreen::drawPlayerTab() {
    bool playing = audioPlayer.isPlaying();
    drawPixelCat(12, playing ? 28 : 32, 2, CatPose::SIT, true);
    if (playing) {
        drawPixelDog(6, 66, 1, _animFrame ? DogPose::RUN_1 : DogPose::RUN_2, true);
        M5Cardputer.Display.setTextDatum(MC_DATUM);
        M5Cardputer.Display.setTextColor(0xFC62, COL_BG);
        M5Cardputer.Display.drawString(_animFrame ? "♪" : "♫", 56, _animFrame ? 26 : 30);
    }

    M5Cardputer.Display.fillRoundRect(66, 20, 168, 56, 6, COL_CARD);
    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextSize(1);

    String srcBadge = audioPlayer.isOnlineStream() ? "ONLINE" : "OFFLINE";
    M5Cardputer.Display.setTextColor(COL_ACCENT, COL_CARD);
    M5Cardputer.Display.drawString(srcBadge, 72, 25);

    String stText = "Berhenti";
    uint16_t stCol = COL_MUTED;
    if (playing) { stText = "MEMUTAR"; stCol = COL_GREEN; }
    else if (audioPlayer.getState() == PlayerState::PAUSED) { stText = "DIJEDA"; stCol = COL_ACCENT; }
    else if (audioPlayer.getState() == PlayerState::ERROR) { stText = "ERROR"; stCol = COL_RED; }

    M5Cardputer.Display.setTextDatum(TR_DATUM);
    M5Cardputer.Display.setTextColor(stCol, COL_CARD);
    M5Cardputer.Display.drawString(stText, 228, 25);

    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
    String title = audioPlayer.getCurrentTitle();
    if (title.isEmpty()) title = "Belum ada lagu";
    M5Cardputer.Display.drawString(truncStr(title, 24), 72, 42);

    if (!audioPlayer.getLastError().isEmpty()) {
        M5Cardputer.Display.setTextColor(COL_RED, COL_CARD);
        M5Cardputer.Display.drawString(truncStr(audioPlayer.getLastError(), 24), 72, 58);
    }

    // Volume bar
    M5Cardputer.Display.fillRoundRect(66, 78, 168, 14, 4, COL_CARD);
    int barW = (int)audioPlayer.getVolume() * 164 / 100;
    if (barW > 0) M5Cardputer.Display.fillRoundRect(68, 80, barW, 10, 3, COL_GREEN);
    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
    M5Cardputer.Display.drawString("Vol: " + String(audioPlayer.getVolume()) + "%", 150, 85);

    // Clear bottom controls: Prev | Pause/Play | Stop | Next
    M5Cardputer.Display.fillRoundRect(6, 97, 50, 16, 4, COL_CARD);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
    M5Cardputer.Display.drawString("[A]<<", 31, 105);

    uint16_t ppCol = playing ? COL_YELLOW : COL_ACCENT;
    M5Cardputer.Display.fillRoundRect(60, 97, 74, 16, 4, ppCol);
    M5Cardputer.Display.setTextColor(COL_BG, ppCol);
    M5Cardputer.Display.drawString(playing ? "[Spc]Pause" : "[Spc]Play", 97, 105);

    M5Cardputer.Display.fillRoundRect(138, 97, 44, 16, 4, COL_RED);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_RED);
    M5Cardputer.Display.drawString("[S]Stop", 160, 105);

    M5Cardputer.Display.fillRoundRect(186, 97, 48, 16, 4, COL_CARD);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
    M5Cardputer.Display.drawString("[D]>>", 210, 105);
}

void UIScreen::drawSearchTab() {
    uint16_t border = _typingSearch ? COL_GREEN : COL_ACCENT;
    M5Cardputer.Display.fillRoundRect(6, 19, 228, 18, 4, COL_CARD);
    M5Cardputer.Display.drawRoundRect(6, 19, 228, 18, 4, border);
    M5Cardputer.Display.setTextDatum(ML_DATUM);
    M5Cardputer.Display.setTextSize(1);
    if (_searchQuery.isEmpty()) {
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_CARD);
        M5Cardputer.Display.drawString("Ketik judul + Enter...", 11, 28);
    } else {
        M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);
        String disp = _typingSearch ? (_searchQuery + "_") : _searchQuery;
        M5Cardputer.Display.drawString(truncStr(disp, 34), 11, 28);
    }

    const auto& results = musicSearch.getResults();
    if (results.empty()) {
        drawPixelCat(14, 48, 2, CatPose::SIT, true);
        M5Cardputer.Display.setTextDatum(ML_DATUM);
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
        String msg = !wifiMgr.isConnected() ? "Nyalakan WiFi dulu!"
                   : (musicSearch.getLastError().isEmpty() ? "Ketik judul + Enter!" : musicSearch.getLastError());
        M5Cardputer.Display.drawString(truncStr(msg, 28), 60, 68);
        return;
    }

    int page = _searchCursor / 3;
    int startIdx = page * 3;
    for (int i = 0; i < 3; ++i) {
        int idx = startIdx + i;
        if (idx >= (int)results.size()) break;
        int ry = 40 + i * 22;
        bool sel = (!_typingSearch && idx == _searchCursor);
        uint16_t bg = sel ? 0x1A4B : COL_CARD;
        M5Cardputer.Display.fillRoundRect(6, ry, 228, 20, 4, bg);
        if (sel) M5Cardputer.Display.drawRoundRect(6, ry, 228, 20, 4, COL_ACCENT);
        M5Cardputer.Display.setTextDatum(ML_DATUM);
        M5Cardputer.Display.setTextColor(COL_WHITE, bg);
        M5Cardputer.Display.drawString(truncStr(results[idx].title, 26), 10, ry + 6);
        M5Cardputer.Display.setTextColor(COL_MUTED, bg);
        M5Cardputer.Display.drawString(truncStr(results[idx].duration + " " + results[idx].sizeText, 30), 10, ry + 15);
    }

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    if (_typingSearch) {
        M5Cardputer.Display.drawString("[Enter] Cari   [Tab] Tab Lain", 120, 110);
    } else {
        M5Cardputer.Display.drawString("[;/.]Pilih [Enter]Detail [F]Ketik", 120, 110);
    }
}

void UIScreen::drawOfflineTab() {
    const auto& tracks = audioPlayer.getOfflineTracks();
    M5Cardputer.Display.setTextDatum(ML_DATUM);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COL_ACCENT, COL_BG);
    M5Cardputer.Display.drawString("Offline (/Lagu): " + String(tracks.size()), 8, 24);

    if (!audioPlayer.isSDAvailable()) {
        M5Cardputer.Display.setTextDatum(MC_DATUM);
        M5Cardputer.Display.setTextColor(COL_RED, COL_BG);
        M5Cardputer.Display.drawString("SD Card tidak terdeteksi!", 120, 68);
        return;
    }
    if (tracks.empty()) {
        drawPixelCat(14, 46, 2, CatPose::SIT, true);
        M5Cardputer.Display.setTextDatum(ML_DATUM);
        M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
        M5Cardputer.Display.drawString("Belum ada .mp3 di /Lagu", 60, 64);
        return;
    }

    int page = _offlineCursor / 3;
    int startIdx = page * 3;
    for (int i = 0; i < 3; ++i) {
        int idx = startIdx + i;
        if (idx >= (int)tracks.size()) break;
        int ry = 35 + i * 23;
        bool sel = (idx == _offlineCursor);
        uint16_t bg = sel ? 0x1A4B : COL_CARD;
        M5Cardputer.Display.fillRoundRect(6, ry, 228, 21, 4, bg);
        if (sel) M5Cardputer.Display.drawRoundRect(6, ry, 228, 21, 4, COL_ACCENT);
        M5Cardputer.Display.setTextDatum(ML_DATUM);
        M5Cardputer.Display.setTextColor(COL_WHITE, bg);
        M5Cardputer.Display.drawString(truncStr(tracks[idx].name, 34), 10, ry + 10);
    }

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_MUTED, COL_BG);
    M5Cardputer.Display.drawString("[;/.]Pilih [Enter]Putar [Del]Hapus", 120, 110);
}

void UIScreen::drawWifiTab() {
    M5Cardputer.Display.fillRoundRect(6, 20, 228, 72, 5, COL_CARD);
    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_CARD);

    if (!wifiMgr.isEnabled()) {
        M5Cardputer.Display.setTextColor(COL_RED, COL_CARD);
        M5Cardputer.Display.drawString("WiFi: OFF (Tekan [T] untuk ON)", 12, 32);
    } else if (wifiMgr.isAPMode()) {
        M5Cardputer.Display.drawString("Mode AP: " + wifiMgr.getAPSSID(), 12, 28);
        M5Cardputer.Display.drawString("Web : http://192.168.4.1", 12, 44);
    } else if (wifiMgr.isConnected()) {
        M5Cardputer.Display.drawString("SSID: " + truncStr(wifiMgr.getSSID(), 26), 12, 26);
        M5Cardputer.Display.drawString("Web : http://" + wifiMgr.getIP(), 12, 42);
        M5Cardputer.Display.drawString("mDNS: http://m5player.local", 12, 56);
    } else {
        M5Cardputer.Display.drawString("WiFi ON - Belum tersambung", 12, 32);
    }

    String sdText = audioPlayer.isSDAvailable()
        ? ("SD  : OK (Sisa " + String((unsigned long)audioPlayer.getSDFreeMB()) + " MB)")
        : "SD  : Tidak terdeteksi";
    M5Cardputer.Display.drawString(sdText, 12, 74);

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_ACCENT, COL_BG);
    M5Cardputer.Display.drawString("[T] WiFi On/Off   [S] Ganti WiFi", 120, 105);
}

void UIScreen::drawResultModal() {
    const auto& results = musicSearch.getResults();
    if (_selectedResult < 0 || _selectedResult >= (int)results.size()) return;
    const auto& r = results[_selectedResult];

    M5Cardputer.Display.fillRoundRect(10, 18, 220, 96, 6, 0x18E6);
    M5Cardputer.Display.drawRoundRect(10, 18, 220, 96, 6, COL_ACCENT);

    M5Cardputer.Display.setTextDatum(TL_DATUM);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COL_WHITE, 0x18E6);
    M5Cardputer.Display.drawString(truncStr(r.title, 32), 18, 25);
    M5Cardputer.Display.setTextColor(COL_MUTED, 0x18E6);
    M5Cardputer.Display.drawString(truncStr(r.artist, 32), 18, 39);
    M5Cardputer.Display.drawString(r.duration + "  |  " + r.sizeText, 18, 53);

    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.fillRoundRect(18, 70, 96, 20, 4, COL_ACCENT);
    M5Cardputer.Display.setTextColor(COL_BG, COL_ACCENT);
    M5Cardputer.Display.drawString("[S] Stream", 66, 80);

    M5Cardputer.Display.fillRoundRect(126, 70, 96, 20, 4, COL_GREEN);
    M5Cardputer.Display.setTextColor(COL_WHITE, COL_GREEN);
    M5Cardputer.Display.drawString("[D] Download", 174, 80);

    M5Cardputer.Display.setTextColor(COL_MUTED, 0x18E6);
    M5Cardputer.Display.drawString("[Btn / Esc] Tutup", 120, 103);
}

void UIScreen::drawDownloadProgress(size_t current, size_t total) {
    M5Cardputer.Display.fillRect(18, 94, 204, 16, 0x18E6);
    M5Cardputer.Display.drawRect(18, 95, 204, 14, COL_WHITE);
    if (total > 0) {
        int w = (int)((uint64_t)current * 200 / total);
        M5Cardputer.Display.fillRect(20, 97, w, 10, COL_GREEN);
    }
    M5Cardputer.Display.setTextDatum(MC_DATUM);
    M5Cardputer.Display.setTextColor(COL_WHITE, 0x18E6);
    int pct = (total > 0) ? (int)((uint64_t)current * 100 / total) : 0;
    M5Cardputer.Display.drawString(String(pct) + "%", 120, 102);
}

void UIScreen::handleKeyboard() {
    auto status = M5Cardputer.Keyboard.keysState();

    // Scan every character in the word buffer. word[0] can be stale during
    // key rollover and modifiers are not part of word.
    char ch = 0;
    bool escChord = false;
    bool hasBacktick = false;
    for (char c : status.word) {
        if (c == 0x1B) escChord = true;
        if (c == '`' || c == '~') hasBacktick = true;
        if (ch == 0 && c >= 32 && c <= 126) {
            ch = c;
        }
    }

    // Back = Esc / Fn+` / plain ` key outside text fields.
    bool typing = (_mode == ScreenMode::MP3_APP && _tab == UITab::SEARCH && _typingSearch) ||
                  (_mode == ScreenMode::WIFI_APP && _wifiSub == WifiSubState::ENTER_PASS);
    bool isEsc = escChord || (hasBacktick && (status.fn || !typing));

    if (_mode == ScreenMode::WELCOME) {
        if (ch == 'o' || ch == 'O') {
            sfxMove();
            _rotation = (_rotation + 2) % 4;
            ensureHorizontal();
            _dirty = true;
            return;
        }
        sfxSelect();
        _mode = ScreenMode::LAUNCHER;
        _dirty = true;
        return;
    }

    if (_mode == ScreenMode::LAUNCHER) {
        handleLauncherKey(ch, status.enter, isEsc);
        return;
    }

    if (_mode == ScreenMode::BLOCK_RUSH_APP) {
        if (!blockRush.handleKey(ch, status.enter, isEsc, status.tab, status.del)) {
            _mode = ScreenMode::LAUNCHER;
            _dirty = true;
        }
        return;
    }

    if (_mode == ScreenMode::WIFI_APP) {
        handleWifiAppKey(ch, status.enter, isEsc, status.del);
        return;
    }

    if (_mode == ScreenMode::SYSINFO_APP) {
        if (isEsc || status.del || status.enter || ch == 'q' || ch == 'Q') {
            handleBackButton();
        }
        return;
    }

    handleMp3Key(ch, status.enter, isEsc, status.tab, status.del);
}

void UIScreen::handleLauncherKey(char ch, bool isEnter, bool isEsc) {
    if (isEsc) {
        handleBackButton();
        return;
    }
    if (ch == 'o' || ch == 'O') {
        sfxMove();
        _rotation = (_rotation + 2) % 4;
        ensureHorizontal();
        _dirty = true;
        return;
    }

    if (ch == ',' || ch == 'a' || ch == 'A' || ch == ';') {
        sfxMove();
        _launcherCursor = (_launcherCursor - 1 + APP_COUNT) % APP_COUNT;
        _dirty = true;
    } else if (ch == '/' || ch == 'd' || ch == 'D' || ch == '.') {
        sfxMove();
        _launcherCursor = (_launcherCursor + 1) % APP_COUNT;
        _dirty = true;
    } else if (isEnter || ch == ' ') {
        ScreenMode target = APPS[_launcherCursor].target;
        if (target != ScreenMode::LAUNCHER) {
            if (target == ScreenMode::MP3_APP && _tab == UITab::OFFLINE) {
                audioPlayer.refreshOfflineList();
            }
            if (target == ScreenMode::BLOCK_RUSH_APP) {
                blockRush.begin();
            }
            if (target == ScreenMode::WIFI_APP) {
                _wifiSub = WifiSubState::INFO;
            }
            playRunTransition(target);
        } else {
            sfxBack();
        }
    }
}

void UIScreen::handleWifiAppKey(char ch, bool isEnter, bool isEsc, bool isDel) {
    if (_wifiSub == WifiSubState::ENTER_PASS) {
        if (isEsc) {
            sfxBack();
            _wifiSub = WifiSubState::SCAN_LIST;
            _dirty = true;
        } else if (isEnter) {
            sfxSelect();
            String ssid = _wifiList[_wifiCursor].ssid;
            showSplash("Menghubungkan " + ssid + "...");
            bool ok = wifiMgr.saveAndConnect(ssid, _wifiPassInput);
            if (ok) {
                webUI.begin();
                showSplash("Terhubung: " + wifiMgr.getIP());
                delay(900);
            } else {
                showSplash("Gagal konek ke " + ssid);
                delay(1200);
            }
            _wifiSub = WifiSubState::INFO;
            _dirty = true;
        } else if (isDel) {
            if (!_wifiPassInput.isEmpty()) {
                _wifiPassInput.remove(_wifiPassInput.length() - 1);
                _dirty = true;
            }
        } else if (ch >= 32 && ch <= 126 && _wifiPassInput.length() < 40) {
            _wifiPassInput += ch;
            _dirty = true;
        }
        return;
    }

    if (isEsc) {
        handleBackButton();
        return;
    }

    if (_wifiSub == WifiSubState::SCAN_LIST) {
        if ((ch == ';' || ch == 'w' || ch == 'W') && _wifiCursor > 0) {
            sfxMove();
            _wifiCursor--;
            _dirty = true;
        } else if ((ch == '.' || ch == 's' || ch == 'S') && _wifiCursor + 1 < (int)_wifiList.size()) {
            sfxMove();
            _wifiCursor++;
            _dirty = true;
        } else if (isEnter && !_wifiList.empty()) {
            sfxSelect();
            _wifiPassInput = "";
            _wifiSub = WifiSubState::ENTER_PASS;
            _dirty = true;
        }
        return;
    }

    // WifiSubState::INFO
    if (ch == 't' || ch == 'T') {
        sfxSelect();
        showSplash(wifiMgr.isEnabled() ? "Mematikan WiFi..." : "Menyalakan WiFi...");
        wifiMgr.toggle();
        if (wifiMgr.isConnected()) {
            webUI.begin();
        }
        _dirty = true;
    } else if (ch == 's' || ch == 'S') {
        sfxSelect();
        showSplash("Memindai WiFi sekitar...");
        wifiMgr.scanNetworks(_wifiList);
        _wifiCursor = 0;
        _wifiSub = WifiSubState::SCAN_LIST;
        _dirty = true;
    } else if (ch == 'a' || ch == 'A') {
        sfxSelect();
        wifiMgr.startAPPortal();
        _dirty = true;
    }
}

void UIScreen::handleMp3Key(char ch, bool isEnter, bool isEsc, bool isTab, bool isDel) {
    if (_selectedResult >= 0) {
        handleModalKey(ch, isEnter, isEsc);
        return;
    }

    if (isTab) {
        sfxMove();
        _tab = (UITab)(((int)_tab + 1) % 4);
        if (_tab == UITab::OFFLINE) {
            audioPlayer.refreshOfflineList();
            _offlineCursor = 0;
        }
        _dirty = true;
        return;
    }

    // Number shortcuts 1-4 when not typing search
    bool typingNow = (_tab == UITab::SEARCH && _typingSearch);
    if (!typingNow && ch >= '1' && ch <= '4') {
        sfxMove();
        _tab = (UITab)(ch - '1');
        if (_tab == UITab::OFFLINE) {
            audioPlayer.refreshOfflineList();
            _offlineCursor = 0;
        }
        _dirty = true;
        return;
    }

    if (_tab == UITab::SEARCH) {
        if (_typingSearch) {
            if (isEsc) {
                sfxBack();
                _typingSearch = false;
                _dirty = true;
            } else if (isEnter) {
                sfxSelect();
                runSearch();
            } else if (isDel) {
                if (!_searchQuery.isEmpty()) {
                    _searchQuery.remove(_searchQuery.length() - 1);
                    _dirty = true;
                }
            } else if (ch >= 32 && ch <= 126 && _searchQuery.length() < 32) {
                _searchQuery += ch;
                _dirty = true;
            }
            return;
        } else {
            const auto& results = musicSearch.getResults();
            if (isEsc) {
                handleBackButton();
            } else if (ch == 'f' || ch == 'F') {
                sfxMove();
                _typingSearch = true;
                _dirty = true;
            } else if (isEnter && !results.empty()) {
                sfxSelect();
                _selectedResult = _searchCursor;
                _dirty = true;
            } else if ((ch == ';' || ch == 'w' || ch == 'W') && _searchCursor > 0) {
                sfxMove();
                _searchCursor--;
                _dirty = true;
            } else if ((ch == '.' || ch == 's' || ch == 'S') && _searchCursor + 1 < (int)results.size()) {
                sfxMove();
                _searchCursor++;
                _dirty = true;
            }
            return;
        }
    }

    if (isEsc) {
        handleBackButton();
        return;
    }

    if (_tab == UITab::PLAYER) {
        if (ch == ' ') {
            audioPlayer.pauseResume();
            _dirty = true;
        } else if (ch == 's' || ch == 'S') {
            audioPlayer.stop();
            sfxBack();
            _dirty = true;
        } else if (ch == ',' || ch == 'a' || ch == 'A') {
            audioPlayer.playPrevOffline();
            _dirty = true;
        } else if (ch == '/' || ch == 'd' || ch == 'D') {
            audioPlayer.playNextOffline();
            _dirty = true;
        } else if (ch == '-' || ch == '_' || ch == '.') {
            int v = (int)audioPlayer.getVolume() - 10;
            audioPlayer.setVolume((uint8_t)max(0, v));
            sfxMove();
            _dirty = true;
        } else if (ch == '=' || ch == '+' || ch == ';') {
            int v = (int)audioPlayer.getVolume() + 10;
            audioPlayer.setVolume((uint8_t)min(100, v));
            sfxMove();
            _dirty = true;
        }
    } else if (_tab == UITab::OFFLINE) {
        const auto& tracks = audioPlayer.getOfflineTracks();
        if (ch == 'r' || ch == 'R') {
            sfxMove();
            audioPlayer.refreshOfflineList();
            _offlineCursor = 0;
            _dirty = true;
        } else if ((ch == ';' || ch == 'w' || ch == 'W') && _offlineCursor > 0) {
            sfxMove();
            _offlineCursor--;
            _dirty = true;
        } else if ((ch == '.' || ch == 's' || ch == 'S') && _offlineCursor + 1 < (int)tracks.size()) {
            sfxMove();
            _offlineCursor++;
            _dirty = true;
        } else if (isEnter && !tracks.empty()) {
            sfxSelect();
            audioPlayer.playOfflineIndex(_offlineCursor);
            _tab = UITab::PLAYER;
            _dirty = true;
        } else if (isDel && !tracks.empty()) {
            sfxBack();
            audioPlayer.deleteOfflineIndex(_offlineCursor);
            if (_offlineCursor >= (int)audioPlayer.getOfflineTracks().size() && _offlineCursor > 0) {
                _offlineCursor--;
            }
            _dirty = true;
        }
    } else if (_tab == UITab::WIFI) {
        if (ch == 't' || ch == 'T') {
            sfxSelect();
            showSplash(wifiMgr.isEnabled() ? "Mematikan WiFi..." : "Menyalakan WiFi...");
            wifiMgr.toggle();
            if (wifiMgr.isConnected()) {
                webUI.begin();
            }
            _dirty = true;
        } else if (ch == 's' || ch == 'S') {
            sfxSelect();
            showSplash("Memindai WiFi sekitar...");
            wifiMgr.scanNetworks(_wifiList);
            _wifiCursor = 0;
            _wifiSub = WifiSubState::SCAN_LIST;
            _mode = ScreenMode::WIFI_APP;
            _dirty = true;
        }
    }
}

void UIScreen::handleModalKey(char c, bool isEnter, bool isEsc) {
    (void)isEnter;
    const auto& results = musicSearch.getResults();
    if (_selectedResult < 0 || _selectedResult >= (int)results.size()) {
        _selectedResult = -1;
        _dirty = true;
        return;
    }
    const auto res = results[_selectedResult];

    if (c == 's' || c == 'S') {
        sfxSelect();
        _selectedResult = -1;
        showSplash("Membuka stream...");
        audioPlayer.playURL(res.url, res.title);
        _tab = UITab::PLAYER;
        _dirty = true;
    } else if (c == 'd' || c == 'D') {
        sfxSelect();
        bool ok = musicSearch.downloadToSD(res.url, res.safeFilename, [this](size_t cur, size_t tot) {
            static uint32_t lastDraw = 0;
            if (millis() - lastDraw > 250 || cur == tot) {
                lastDraw = millis();
                drawDownloadProgress(cur, tot);
            }
        });
        _selectedResult = -1;
        if (ok) {
            showSplash("Tersimpan! Memutar...");
            delay(600);
            audioPlayer.playSD(String(MUSIC_DIR) + "/" + res.safeFilename, res.title);
            _tab = UITab::PLAYER;
        } else {
            showSplash("Gagal: " + musicSearch.getLastError());
            delay(1500);
        }
        _dirty = true;
    } else if (isEsc || c == 'q' || c == 'Q') {
        sfxBack();
        _selectedResult = -1;
        _dirty = true;
    }
}

void UIScreen::runSearch() {
    if (_searchQuery.isEmpty()) {
        _dirty = true;
        return;
    }
    showSplash("Mencari: " + _searchQuery + "...");
    _searchCursor = 0;
    _selectedResult = -1;
    bool ok = musicSearch.searchByTitle(_searchQuery);
    _typingSearch = !ok;
    _dirty = true;
}
