#include "wifi_manager.h"
#include "config.h"
#include <Preferences.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

WifiManager wifiMgr;

static const char AP_PORTAL_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>M5 MP3 Player - WiFi Setup</title>
<style>
  body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:20px;display:flex;justify-content:center}
  .card{background:#1e293b;border-radius:16px;padding:24px;max-width:400px;width:100%;box-shadow:0 10px 25px rgba(0,0,0,.4)}
  h2{margin-top:0;color:#38bdf8}
  label{display:block;margin:12px 0 6px;font-size:14px;color:#94a3b8}
  input,select,button{width:100%;padding:12px;border-radius:10px;border:1px solid #334155;background:#0f172a;color:#f8fafc;font-size:15px;box-sizing:border-box}
  button{background:#0284c7;border:none;font-weight:600;margin-top:16px;cursor:pointer}
  button:hover{background:#0369a1}
  .btn-scan{background:#334155;margin-top:8px}
  .msg{margin-top:14px;padding:10px;border-radius:8px;display:none;font-size:14px}
</style>
</head>
<body>
<div class="card">
  <h2>Setup WiFi M5Stack</h2>
  <p style="font-size:14px;color:#94a3b8">Pilih jaringan WiFi untuk menghubungkan MP3 Player ke internet.</p>
  <label>Jaringan WiFi (SSID)</label>
  <select id="netList" onchange="document.getElementById('ssid').value=this.value">
    <option value="">-- Memindai WiFi... --</option>
  </select>
  <button class="btn-scan" type="button" onclick="scan()">Scan Ulang</button>
  <label>Atau ketik SSID manual</label>
  <input id="ssid" placeholder="Nama WiFi">
  <label>Password WiFi</label>
  <input id="pass" type="password" placeholder="Kosongkan jika open WiFi">
  <button type="button" onclick="save()">Simpan &amp; Hubungkan</button>
  <div id="msg" class="msg"></div>
</div>
<script>
async function scan(){
  const sel=document.getElementById('netList');
  sel.innerHTML='<option>Memindai...</option>';
  try{
    const r=await fetch('/scan');
    const nets=await r.json();
    sel.innerHTML='<option value="">-- Pilih WiFi --</option>';
    nets.forEach(n=>{
      const o=document.createElement('option');
      o.value=n.ssid;
      o.textContent=n.ssid+' ('+n.rssi+' dBm)'+(n.enc?' 🔒':'');
      sel.appendChild(o);
    });
  }catch(e){sel.innerHTML='<option>Gagal scan</option>';}
}
async function save(){
  const ssid=document.getElementById('ssid').value.trim();
  const pass=document.getElementById('pass').value;
  const msg=document.getElementById('msg');
  if(!ssid){alert('Masukkan SSID WiFi');return;}
  msg.style.display='block';msg.style.background='#1e3a8a';
  msg.textContent='Menghubungkan ke '+ssid+'... Perangkat akan restart.';
  try{
    const body=new URLSearchParams({ssid,pass});
    await fetch('/save',{method:'POST',body});
  }catch(e){}
}
scan();
</script>
</body>
</html>
)rawliteral";

void WifiManager::begin() {
    Preferences prefs;
    prefs.begin("wifi", true);
    _enabled = prefs.getBool("enabled", true);
    prefs.end();

    if (!_enabled) {
        WiFi.mode(WIFI_OFF);
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    if (!connectSaved(10000)) {
        // Stay ready in STA mode if no credentials yet, or user can start AP / scan from WiFi app
        _apMode = false;
    }
}

void WifiManager::setEnabled(bool enabled) {
    _enabled = enabled;
    Preferences prefs;
    prefs.begin("wifi", false);
    prefs.putBool("enabled", enabled);
    prefs.end();

    if (!enabled) {
        stopAP();
        WiFi.disconnect(false);
        WiFi.mode(WIFI_OFF);
    } else {
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        connectSaved(8000);
    }
}

void WifiManager::stopAP() {
    if (_apServer) {
        _apServer->stop();
        delete _apServer;
        _apServer = nullptr;
    }
    _dnsServer.stop();
    _apMode = false;
}

bool WifiManager::connectSaved(uint32_t timeoutMs) {
    if (!_enabled) return false;

    Preferences prefs;
    prefs.begin("wifi", true);
    String ssid = prefs.getString("ssid", "");
    String pass = prefs.getString("pass", "");
    prefs.end();

    if (ssid.isEmpty()) {
        return false;
    }

    stopAP();
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(200);
    }

    if (WiFi.status() == WL_CONNECTED) {
        MDNS.begin(MDNS_HOSTNAME);
        return true;
    }
    return false;
}

bool WifiManager::saveAndConnect(const String& ssid, const String& password) {
    _enabled = true;
    Preferences prefs;
    prefs.begin("wifi", false);
    prefs.putBool("enabled", true);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", password);
    prefs.end();

    stopAP();
    return connectSaved(10000);
}

void WifiManager::resetCredentials() {
    Preferences prefs;
    prefs.begin("wifi", false);
    prefs.remove("ssid");
    prefs.remove("pass");
    prefs.end();
    WiFi.disconnect(true, true);
}

void WifiManager::startAPPortal() {
    _enabled = true;
    _apMode = true;
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(WIFI_AP_SSID);
    delay(200);

    _dnsServer.start(53, "*", WiFi.softAPIP());

    if (!_apServer) {
        _apServer = new WebServer(80);
        setupAPRoutes();
        _apServer->begin();
    }
}

void WifiManager::setupAPRoutes() {
    _apServer->on("/", HTTP_GET, [this]() {
        _apServer->send_P(200, "text/html", AP_PORTAL_HTML);
    });

    _apServer->on("/scan", HTTP_GET, [this]() {
        _apServer->send(200, "application/json", scanNetworksJson());
    });

    _apServer->on("/save", HTTP_POST, [this]() {
        String ssid = _apServer->arg("ssid");
        String pass = _apServer->arg("pass");
        if (ssid.isEmpty()) {
            _apServer->send(400, "text/plain", "SSID required");
            return;
        }
        Preferences prefs;
        prefs.begin("wifi", false);
        prefs.putBool("enabled", true);
        prefs.putString("ssid", ssid);
        prefs.putString("pass", pass);
        prefs.end();

        _apServer->send(200, "text/plain", "Saved! Restarting...");
        delay(800);
        ESP.restart();
    });

    _apServer->onNotFound([this]() {
        _apServer->sendHeader("Location", String("http://") + WiFi.softAPIP().toString(), true);
        _apServer->send(302, "text/plain", "");
    });
}

void WifiManager::loop() {
    if (_enabled && _apMode) {
        _dnsServer.processNextRequest();
        if (_apServer) {
            _apServer->handleClient();
        }
    }
}

bool WifiManager::isConnected() const {
    return _enabled && !_apMode && WiFi.status() == WL_CONNECTED;
}

String WifiManager::getSSID() const {
    if (!_enabled) return "OFF";
    return isConnected() ? WiFi.SSID() : String(WIFI_AP_SSID);
}

String WifiManager::getIP() const {
    if (!_enabled) return "OFF";
    return _apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

String WifiManager::getAPSSID() const {
    return String(WIFI_AP_SSID);
}

void WifiManager::scanNetworks(std::vector<WifiNetInfo>& out) {
    out.clear();
    if (!_enabled) {
        WiFi.mode(WIFI_STA);
    }
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n && i < 12; ++i) {
        String s = WiFi.SSID(i);
        if (!s.isEmpty()) {
            out.push_back({s, WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
        }
    }
    WiFi.scanDelete();
}

String WifiManager::scanNetworksJson() {
    std::vector<WifiNetInfo> list;
    scanNetworks(list);
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto& n : list) {
        JsonObject obj = arr.add<JsonObject>();
        obj["ssid"] = n.ssid;
        obj["rssi"] = n.rssi;
        obj["enc"] = n.encrypted;
    }
    String out;
    serializeJson(doc, out);
    return out;
}
