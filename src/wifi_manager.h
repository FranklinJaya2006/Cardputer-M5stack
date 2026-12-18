#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <vector>

struct WifiNetInfo {
    String ssid;
    int32_t rssi;
    bool encrypted;
};

class WifiManager {
public:
    void begin();
    void loop();

    bool isEnabled() const { return _enabled; }
    void setEnabled(bool enabled);
    void toggle() { setEnabled(!_enabled); }

    bool isConnected() const;
    bool isAPMode() const { return _enabled && _apMode; }

    String getSSID() const;
    String getIP() const;
    String getAPSSID() const;

    bool connectSaved(uint32_t timeoutMs = 10000);
    bool saveAndConnect(const String& ssid, const String& password);
    void resetCredentials();
    void startAPPortal();

    void scanNetworks(std::vector<WifiNetInfo>& out);
    String scanNetworksJson();

private:
    bool _enabled = true;
    bool _apMode = false;
    DNSServer _dnsServer;
    WebServer* _apServer = nullptr;

    void stopAP();
    void setupAPRoutes();
};

extern WifiManager wifiMgr;
