#pragma once
#include <Arduino.h>
#include <vector>
#include "wifi_manager.h"

enum class ScreenMode {
    WELCOME = 0,
    LAUNCHER,
    MP3_APP,
    BLOCK_RUSH_APP,
    WIFI_APP,
    SYSINFO_APP
};

enum class UITab {
    PLAYER = 0,
    SEARCH = 1,
    OFFLINE = 2,
    WIFI = 3
};

enum class WifiSubState {
    INFO = 0,
    SCAN_LIST,
    ENTER_PASS
};

class UIScreen {
public:
    void begin();
    void loop();
    void requestRedraw();
    void showSplash(const String& msg);
    int getMode() const { return (int)_mode; }
    int getTab() const { return (int)_tab; }

private:
    ScreenMode _mode = ScreenMode::WELCOME;
    UITab _tab = UITab::PLAYER;
    uint8_t _rotation = 1;
    bool _dirty = true;
    uint32_t _lastHeaderUpdate = 0;
    uint32_t _lastAnimTick = 0;
    bool _animFrame = false;

    // App Launcher state
    int _launcherCursor = 0;

    // Search state
    String _searchQuery = "";
    bool _typingSearch = true;
    int _searchCursor = 0;
    int _selectedResult = -1;

    // Offline list state
    int _offlineCursor = 0;

    // WiFi Scanner & Connect state
    WifiSubState _wifiSub = WifiSubState::INFO;
    std::vector<WifiNetInfo> _wifiList;
    int _wifiCursor = 0;
    String _wifiPassInput = "";

    void ensureHorizontal();
    void updateAnimationOnly();
    void sfxMove();
    void sfxSelect();
    void sfxBack();

    void draw();
    void drawHeader();

    // Dashboard & Apps
    void drawWelcomeScreen();
    void drawLauncherScreen();
    void drawAppIcon(int cx, int cy, int appIdx, bool selected);
    void playRunTransition(ScreenMode target);
    void drawWifiApp();
    void drawSysInfoApp();

    // MP3 App
    void drawTabs();
    void drawPlayerTab();
    void drawSearchTab();
    void drawOfflineTab();
    void drawWifiTab();
    void drawResultModal();
    void drawDownloadProgress(size_t current, size_t total);

    void handleBackButton();
    void handleKeyboard();
    void handleLauncherKey(char ch, bool isEnter, bool isEsc);
    void handleWifiAppKey(char ch, bool isEnter, bool isEsc, bool isDel);
    void handleMp3Key(char ch, bool isEnter, bool isEsc, bool isTab, bool isDel);
    void handleModalKey(char c, bool isEnter, bool isEsc);
    void runSearch();
};

extern UIScreen uiScreen;
