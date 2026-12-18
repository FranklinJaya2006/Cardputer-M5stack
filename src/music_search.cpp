#include "music_search.h"
#include "config.h"
#include "audio_player.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "sd_storage.h"

MusicSearch musicSearch;

String MusicSearch::urlEncode(const String& str) {
    String encoded;
    char buf[4];
    for (size_t i = 0; i < str.length(); ++i) {
        char c = str[i];
        if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded += c;
        } else if (c == ' ') {
            encoded += "%20";
        } else {
            snprintf(buf, sizeof(buf), "%%%02X", (unsigned char)c);
            encoded += buf;
        }
    }
    return encoded;
}

String MusicSearch::sanitizeFilename(const String& name) {
    String out;
    for (size_t i = 0; i < name.length() && out.length() < 48; ++i) {
        char c = name[i];
        if (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_') {
            out += c;
        }
    }
    out.trim();
    if (out.isEmpty()) out = "track";
    out.replace("  ", " ");
    if (!out.endsWith(".mp3")) {
        out += ".mp3";
    }
    return out;
}

String MusicSearch::formatDuration(const String& lenStr) {
    if (lenStr.isEmpty()) return "--:--";
    if (lenStr.indexOf(':') >= 0) return lenStr;
    float secF = lenStr.toFloat();
    int totalSec = (int)secF;
    if (totalSec <= 0) return "--:--";
    int mins = totalSec / 60;
    int secs = totalSec % 60;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
    return String(buf);
}

String MusicSearch::formatSize(uint64_t bytes) {
    if (bytes == 0) return "? MB";
    if (bytes < 1024ULL * 1024ULL) {
        return String((unsigned long)(bytes / 1024ULL)) + " KB";
    }
    float mb = (float)bytes / (1024.0f * 1024.0f);
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1f MB", mb);
    return String(buf);
}

bool MusicSearch::searchByTitle(const String& query) {
    _results.clear();
    _lastError = "";

    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "WiFi belum terhubung";
        return false;
    }

    String trimmed = query;
    trimmed.trim();
    if (trimmed.isEmpty()) {
        _lastError = "Judul lagu kosong";
        return false;
    }

    String searchUrl = "https://archive.org/advancedsearch.php?q=(" +
                       urlEncode(trimmed) +
                       ")+AND+mediatype:(audio)+AND+format:(VBR+MP3)&fl[]=identifier,title,creator&sort[]=downloads+desc&rows=5&page=1&output=json";

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(15000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.begin(client, searchUrl);
    http.addHeader("User-Agent", "M5Stack-MP3-Player/1.0");

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        _lastError = "Cari HTTP " + String(code);
        http.end();
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream());
    http.end();
    if (err) {
        _lastError = String("JSON: ") + err.c_str();
        return false;
    }

    JsonArray docs = doc["response"]["docs"].as<JsonArray>();
    if (docs.isNull() || docs.size() == 0) {
        _lastError = "Lagu tidak ditemukan";
        return false;
    }

    for (JsonObject item : docs) {
        if (_results.size() >= MAX_TRACK_RESULTS) break;
        String id = item["identifier"].as<String>();
        String title = item["title"].as<String>();
        String creator = item["creator"].as<String>();
        if (creator.isEmpty() || creator == "null") creator = "Unknown Artist";
        if (!id.isEmpty()) {
            fetchItemMp3s(id, title, creator);
        }
    }

    if (_results.empty()) {
        _lastError = "Tidak ada file MP3 ditemukan";
        return false;
    }
    return true;
}

void MusicSearch::fetchItemMp3s(const String& identifier, const String& itemTitle, const String& creator) {
    String metaUrl = "https://archive.org/metadata/" + urlEncode(identifier) + "/files";

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(12000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.begin(client, metaUrl);
    http.addHeader("User-Agent", "M5Stack-MP3-Player/1.0");

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        http.end();
        return;
    }

    // Use a filter so we only keep needed fields and save RAM
    JsonDocument filter;
    filter["result"][0]["name"] = true;
    filter["result"][0]["format"] = true;
    filter["result"][0]["size"] = true;
    filter["result"][0]["length"] = true;
    filter["result"][0]["title"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if (err) return;

    JsonArray files = doc["result"].as<JsonArray>();
    int addedForItem = 0;

    for (JsonObject f : files) {
        if (_results.size() >= MAX_TRACK_RESULTS || addedForItem >= 2) break;

        String fname = f["name"].as<String>();
        String lowerName = fname;
        lowerName.toLowerCase();
        if (!lowerName.endsWith(".mp3")) continue;

        uint64_t sizeBytes = f["size"].as<String>().toInt();
        // Skip tiny clips (< 50KB) or huge files (> 30MB)
        if (sizeBytes > 0 && (sizeBytes < 50000 || sizeBytes > 30000000ULL)) continue;

        String trackTitle = f["title"].as<String>();
        if (trackTitle.isEmpty() || trackTitle == "null") {
            trackTitle = itemTitle;
        }

        SearchResult res;
        res.identifier = identifier;
        res.title = trackTitle;
        res.artist = creator;
        res.duration = formatDuration(f["length"].as<String>());
        res.sizeBytes = sizeBytes;
        res.sizeText = formatSize(sizeBytes);
        res.url = "https://archive.org/download/" + urlEncode(identifier) + "/" + urlEncode(fname);
        res.safeFilename = sanitizeFilename(trackTitle);

        _results.push_back(res);
        addedForItem++;
    }
}

bool MusicSearch::downloadToSD(const String& url, const String& filename, DownloadProgressCb cb) {
    _lastError = "";
    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "WiFi belum terhubung";
        return false;
    }
    if (!audioPlayer.isSDAvailable() && !audioPlayer.initSD()) {
        _lastError = "SD card tidak terdeteksi";
        return false;
    }

    // Stop active playback to free SD/WiFi resources cleanly
    audioPlayer.stop();

    String safeName = sanitizeFilename(filename);
    String destPath = String(MUSIC_DIR) + "/" + safeName;

    WiFiClientSecure secClient;
    WiFiClient plainClient;
    HTTPClient http;

    bool isHttps = url.startsWith("https://");
    if (isHttps) {
        secClient.setInsecure();
        http.begin(secClient, url);
    } else {
        http.begin(plainClient, url);
    }

    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setRedirectLimit(5);
    http.setTimeout(15000);
    http.addHeader("User-Agent", "M5Stack-MP3-Player/1.0");

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        _lastError = "Download gagal, HTTP " + String(code);
        http.end();
        return false;
    }

    int total = http.getSize();
    FsFile outFile = sd.open(destPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
    if (!outFile.isOpen()) {
        _lastError = "Gagal membuat file di SD";
        http.end();
        return false;
    }

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[4096];
    size_t downloaded = 0;
    uint32_t lastActivity = millis();

    while (http.connected() && (total <= 0 || downloaded < (size_t)total)) {
        int avail = stream->available();
        if (avail > 0) {
            int toRead = min(avail, (int)sizeof(buf));
            int n = stream->readBytes(buf, toRead);
            if (n > 0) {
                outFile.write(buf, n);
                downloaded += n;
                lastActivity = millis();
                if (cb) cb(downloaded, (total > 0) ? (size_t)total : 0);
            }
        } else {
            if (millis() - lastActivity > 10000) {
                break;
            }
            delay(2);
        }
    }

    outFile.close();
    http.end();

    if (downloaded < 1024) {
        sd.remove(destPath.c_str());
        _lastError = "File terunduh tidak lengkap";
        return false;
    }

    audioPlayer.refreshOfflineList();
    return true;
}
