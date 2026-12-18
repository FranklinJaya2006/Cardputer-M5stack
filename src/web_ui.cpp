#include "web_ui.h"
#include "config.h"
#include "wifi_manager.h"
#include "audio_player.h"
#include "music_search.h"

#include <WebServer.h>
#include <ArduinoJson.h>

WebUI webUI;
static WebServer s_server(80);

static const char WEB_APP_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>M5Stack MP3 Player</title>
<style>
  :root{--bg:#0b1120;--card:#162032;--accent:#38bdf8;--acc2:#22c55e;--danger:#ef4444;--txt:#e2e8f0;--mut:#94a3b8}
  *{box-sizing:border-box}
  body{margin:0;font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--txt);padding:16px;max-width:720px;margin:auto}
  h1{font-size:20px;margin:0 0 12px;color:var(--accent);display:flex;justify-content:space-between;align-items:center}
  .badge{font-size:12px;background:#1e293b;color:var(--mut);padding:4px 10px;border-radius:999px}
  .card{background:var(--card);border-radius:14px;padding:16px;margin-bottom:14px;border:1px solid #1e293b}
  .title{font-weight:700;font-size:16px;margin-bottom:4px;word-break:break-word}
  .sub{font-size:13px;color:var(--mut);margin-bottom:10px}
  .row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
  input{flex:1;min-width:160px;padding:10px 12px;border-radius:10px;border:1px solid #334155;background:#0f172a;color:#fff;font-size:14px}
  button{padding:9px 14px;border:none;border-radius:10px;font-weight:600;font-size:13px;cursor:pointer;background:#0284c7;color:#fff}
  button:hover{opacity:.9}
  button.sec{background:#334155}
  button.ok{background:#16a34a}
  button.del{background:#dc2626}
  .item{padding:10px 0;border-top:1px solid #1e293b;display:flex;justify-content:space-between;align-items:center;gap:10px}
  .item:first-child{border-top:none}
  .meta{flex:1;min-width:0}
  .meta b{display:block;font-size:14px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
  .meta small{color:var(--mut);font-size:12px}
  .toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:#0284c7;color:#fff;padding:10px 18px;border-radius:10px;display:none;z-index:99;font-size:14px}
  input[type=range]{padding:0;min-width:120px}
</style>
</head>
<body>
<h1>M5Stack MP3 Player <span id="netBadge" class="badge">...</span></h1>

<div class="card">
  <div class="title" id="nowTitle">Tidak ada lagu diputar</div>
  <div class="sub" id="nowMeta">Siap</div>
  <div class="row" style="margin-bottom:10px">
    <button class="sec" onclick="ctrl('prev')">⏮ Prev</button>
    <button onclick="ctrl('pause')" id="btnPause">⏯ Play/Pause</button>
    <button class="sec" onclick="ctrl('stop')">⏹ Stop</button>
    <button class="sec" onclick="ctrl('next')">⏭ Next</button>
  </div>
  <div class="row">
    <span style="font-size:13px;color:var(--mut)">Volume: <b id="volVal">80</b>%</span>
    <input type="range" id="volRange" min="0" max="100" value="80" onchange="setVol(this.value)">
  </div>
</div>

<div class="card">
  <div class="title">Cari Lagu dari Internet</div>
  <div class="sub">Ketik judul lagu, lalu pilih Stream (Preview) atau Download ke SD Card.</div>
  <div class="row">
    <input id="q" placeholder="Contoh: Beethoven, Jazz, Lofi..." onkeydown="if(event.key==='Enter')search()">
    <button onclick="search()">🔍 Cari</button>
  </div>
  <div id="searchResults" style="margin-top:10px"></div>
</div>

<div class="card">
  <div class="title">Link MP3 Langsung (Opsional)</div>
  <div class="row" style="margin-top:8px">
    <input id="directUrl" placeholder="https://.../lagu.mp3">
    <button onclick="playDirect()">▶ Stream</button>
    <button class="ok" onclick="dlDirect()">⬇ Simpan</button>
  </div>
</div>

<div class="card">
  <div class="row" style="justify-content:space-between">
    <div class="title" style="margin:0">Lagu Offline (SD Card)</div>
    <button class="sec" onclick="loadOffline()">↻ Refresh</button>
  </div>
  <div class="sub" id="sdInfo">Memeriksa SD Card...</div>
  <div id="offlineList"></div>
</div>

<div class="card">
  <div class="row" style="justify-content:space-between">
    <span class="sub" style="margin:0">Pengaturan WiFi</span>
    <button class="del" onclick="resetWifi()">Reset WiFi</button>
  </div>
</div>

<div id="toast" class="toast"></div>

<script>
function toast(msg){
  const t=document.getElementById('toast');
  t.textContent=msg;t.style.display='block';
  setTimeout(()=>t.style.display='none',3000);
}
async function refreshStatus(){
  try{
    const r=await fetch('/api/status');
    const d=await r.json();
    document.getElementById('netBadge').textContent=d.ssid+' • '+d.ip;
    document.getElementById('nowTitle').textContent=d.title||'Tidak ada lagu diputar';
    document.getElementById('nowMeta').textContent=d.state+' • '+(d.online?'Online Stream':'Offline SD')+(d.error?' • '+d.error:'');
    document.getElementById('volVal').textContent=d.volume;
    document.getElementById('volRange').value=d.volume;
    document.getElementById('sdInfo').textContent=d.sd?'SD Card siap • Sisa '+d.sdFreeMB+' MB':'SD Card tidak terdeteksi';
  }catch(e){}
}
async function ctrl(action){
  await fetch('/api/control',{method:'POST',body:new URLSearchParams({action})});
  refreshStatus();
}
async function setVol(v){
  document.getElementById('volVal').textContent=v;
  await fetch('/api/control',{method:'POST',body:new URLSearchParams({action:'vol',value:v})});
}
async function search(){
  const q=document.getElementById('q').value.trim();
  if(!q)return;
  const box=document.getElementById('searchResults');
  box.innerHTML='<div class="sub">Mencari di Internet Archive... (tunggu beberapa detik)</div>';
  try{
    const r=await fetch('/api/search?q='+encodeURIComponent(q));
    const d=await r.json();
    if(d.error){box.innerHTML='<div class="sub">'+d.error+'</div>';return;}
    if(!d.results||!d.results.length){box.innerHTML='<div class="sub">Tidak ada hasil.</div>';return;}
    box.innerHTML='';
    d.results.forEach(item=>{
      const div=document.createElement('div');
      div.className='item';
      div.innerHTML=`<div class="meta"><b>${esc(item.title)}</b><small>${esc(item.artist)} • ${esc(item.duration)} • ${esc(item.size)}</small></div>`;
      const b1=document.createElement('button');
      b1.textContent='▶ Stream';
      b1.onclick=()=>playUrl(item.url,item.title);
      const b2=document.createElement('button');
      b2.className='ok';
      b2.textContent='⬇ Offline';
      b2.onclick=()=>dlUrl(item.url,item.filename);
      div.appendChild(b1);div.appendChild(b2);
      box.appendChild(div);
    });
  }catch(e){box.innerHTML='<div class="sub">Gagal mencari.</div>';}
}
async function playUrl(url,title){
  toast('Memulai stream...');
  await fetch('/api/play/url',{method:'POST',body:new URLSearchParams({url,title})});
  refreshStatus();
}
async function dlUrl(url,filename){
  toast('Mengunduh ke SD Card... mohon tunggu');
  const r=await fetch('/api/download',{method:'POST',body:new URLSearchParams({url,filename})});
  const d=await r.json();
  toast(d.ok?'Berhasil disimpan ke SD!':('Gagal: '+d.error));
  loadOffline();refreshStatus();
}
function playDirect(){
  const u=document.getElementById('directUrl').value.trim();
  if(u)playUrl(u,'Direct Stream');
}
function dlDirect(){
  const u=document.getElementById('directUrl').value.trim();
  if(u)dlUrl(u,'custom_'+Date.now()+'.mp3');
}
async function loadOffline(){
  try{
    const r=await fetch('/api/offline');
    const list=await r.json();
    const box=document.getElementById('offlineList');
    if(!list.length){box.innerHTML='<div class="sub">Belum ada lagu offline di /Lagu</div>';return;}
    box.innerHTML='';
    list.forEach((t,i)=>{
      const div=document.createElement('div');
      div.className='item';
      const mb=(t.size/(1024*1024)).toFixed(1)+' MB';
      div.innerHTML=`<div class="meta"><b>${esc(t.name)}</b><small>${mb}</small></div>`;
      const b1=document.createElement('button');
      b1.textContent='▶ Putar';
      b1.onclick=async()=>{await fetch('/api/offline/play',{method:'POST',body:new URLSearchParams({index:i})});refreshStatus();};
      const b2=document.createElement('button');
      b2.className='del';b2.textContent='🗑';
      b2.onclick=async()=>{await fetch('/api/offline/delete',{method:'POST',body:new URLSearchParams({index:i})});loadOffline();refreshStatus();};
      div.appendChild(b1);div.appendChild(b2);
      box.appendChild(div);
    });
  }catch(e){}
}
async function resetWifi(){
  if(!confirm('Reset WiFi dan masuk ke mode Setup AP?'))return;
  await fetch('/api/wifi/reset',{method:'POST'});
  toast('WiFi direset. Perangkat restart...');
}
function esc(s){return String(s||'').replace(/[&<>"']/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));}
refreshStatus();loadOffline();setInterval(refreshStatus,3000);
</script>
</body>
</html>
)rawliteral";

static String stateToStr(PlayerState st) {
    switch (st) {
        case PlayerState::PLAYING: return "Memutar";
        case PlayerState::PAUSED:  return "Dijeda";
        case PlayerState::ERROR:   return "Error";
        default:                   return "Berhenti";
    }
}

void WebUI::begin() {
    if (_started || !wifiMgr.isConnected()) return;

    s_server.on("/", HTTP_GET, []() {
        s_server.send_P(200, "text/html", WEB_APP_HTML);
    });

    s_server.on("/api/status", HTTP_GET, []() {
        JsonDocument doc;
        doc["state"] = stateToStr(audioPlayer.getState());
        doc["playing"] = audioPlayer.isPlaying();
        doc["online"] = audioPlayer.isOnlineStream();
        doc["title"] = audioPlayer.getCurrentTitle();
        doc["error"] = audioPlayer.getLastError();
        doc["volume"] = audioPlayer.getVolume();
        doc["ssid"] = wifiMgr.getSSID();
        doc["ip"] = wifiMgr.getIP();
        doc["sd"] = audioPlayer.isSDAvailable();
        doc["sdFreeMB"] = audioPlayer.getSDFreeMB();
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
    });

    s_server.on("/api/search", HTTP_GET, [this]() {
        String q = s_server.arg("q");
        JsonDocument doc;
        bool ok = musicSearch.searchByTitle(q);
        if (!ok) {
            doc["error"] = musicSearch.getLastError();
        } else {
            JsonArray arr = doc["results"].to<JsonArray>();
            for (const auto& r : musicSearch.getResults()) {
                JsonObject o = arr.add<JsonObject>();
                o["title"] = r.title;
                o["artist"] = r.artist;
                o["duration"] = r.duration;
                o["size"] = r.sizeText;
                o["url"] = r.url;
                o["filename"] = r.safeFilename;
            }
        }
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
        notifyChange();
    });

    s_server.on("/api/play/url", HTTP_POST, [this]() {
        String url = s_server.arg("url");
        String title = s_server.arg("title");
        bool ok = audioPlayer.playURL(url, title);
        JsonDocument doc;
        doc["ok"] = ok;
        doc["error"] = audioPlayer.getLastError();
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
        notifyChange();
    });

    s_server.on("/api/download", HTTP_POST, [this]() {
        String url = s_server.arg("url");
        String filename = s_server.arg("filename");
        bool ok = musicSearch.downloadToSD(url, filename);
        JsonDocument doc;
        doc["ok"] = ok;
        doc["error"] = musicSearch.getLastError();
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
        notifyChange();
    });

    s_server.on("/api/offline", HTTP_GET, []() {
        audioPlayer.refreshOfflineList();
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (const auto& t : audioPlayer.getOfflineTracks()) {
            JsonObject o = arr.add<JsonObject>();
            o["name"] = t.name;
            o["size"] = t.size;
        }
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
    });

    s_server.on("/api/offline/play", HTTP_POST, [this]() {
        int idx = s_server.arg("index").toInt();
        bool ok = audioPlayer.playOfflineIndex(idx);
        JsonDocument doc;
        doc["ok"] = ok;
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
        notifyChange();
    });

    s_server.on("/api/offline/delete", HTTP_POST, [this]() {
        int idx = s_server.arg("index").toInt();
        bool ok = audioPlayer.deleteOfflineIndex(idx);
        JsonDocument doc;
        doc["ok"] = ok;
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
        notifyChange();
    });

    s_server.on("/api/control", HTTP_POST, [this]() {
        String action = s_server.arg("action");
        if (action == "pause") audioPlayer.pauseResume();
        else if (action == "stop") audioPlayer.stop();
        else if (action == "next") audioPlayer.playNextOffline();
        else if (action == "prev") audioPlayer.playPrevOffline();
        else if (action == "vol") {
            int v = s_server.arg("value").toInt();
            audioPlayer.setVolume((uint8_t)constrain(v, 0, 100));
        }
        s_server.send(200, "application/json", "{\"ok\":true}");
        notifyChange();
    });

    s_server.on("/api/wifi/reset", HTTP_POST, []() {
        s_server.send(200, "application/json", "{\"ok\":true}");
        delay(400);
        wifiMgr.resetCredentials();
        ESP.restart();
    });

    s_server.begin();
    _started = true;
}

void WebUI::loop() {
    if (_started) {
        s_server.handleClient();
    }
}
