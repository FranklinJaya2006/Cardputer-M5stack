#include "audio_player.h"
#include "config.h"

#include <M5Unified.h>
#include "sd_storage.h"
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#include <AudioFileSource.h>
#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceID3.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
#include <atomic>

SdFs sd;
AudioPlayer audioPlayer;
// Last audio step reached; shown on screen by the freeze watchdog.
static volatile int s_stage = 0;
extern volatile uint32_t g_mainIter;

// ---------------------------------------------------------------------------
// AudioOutputM5Speaker: M5Unified speaker output driven by buffer release
// callbacks (same design as M5Unified's WebRadio_with_ESP8266Audio example).
// The speaker task calls bufferReleased() once it is done reading a buffer.
// ---------------------------------------------------------------------------
class AudioOutputM5Speaker : public AudioOutput {
public:
    AudioOutputM5Speaker(m5::Speaker_Class* m5sound, uint8_t virtual_sound_channel = 0)
        : _m5sound(m5sound), _virtual_ch(virtual_sound_channel) {
        for (auto& b : _busy) b = false;
    }

    ~AudioOutputM5Speaker() override {}

    // Call once after M5.begin(), before the first sound is played.
    void setup() {
        _m5sound->setBufferReleaseCallback(this, bufferReleased);
    }

    bool begin() override { return true; }

    bool ConsumeSample(int16_t sample[2]) override {
        if (_buffer_index < buf_size) {
            _buffer[_index][_buffer_index] = sample[0];
            _buffer[_index][_buffer_index + 1] = sample[1];
            _buffer_index += 2;
            return true;
        }
        flush();
        return false;
    }

    void flush() override {
        if (_buffer_index == 0) return;

        s_stage = 30;
        _busy[_index] = true;
        bool queued = _m5sound->playRaw(_buffer[_index], _buffer_index, hertz, true, 1, _virtual_ch);
        if (!queued) {
            _busy[_index] = false;
        }
        if (++_index >= buf_count) _index = 0;
        _buffer_index = 0;

        s_stage = 31;
        // Wait until the buffer we will fill next has been released.
        waitReleased(_index);
        s_stage = 32;
    }

    bool stop() override {
        // Let already queued buffers play out so the speaker task releases
        // them through the callback. Do not call Speaker.stop(): discarded
        // requests never invoke the callback and would leave _busy stuck.
        flush();
        for (size_t i = 0; i < buf_count; ++i) {
            waitReleased(i);
        }
        return true;
    }

private:
    m5::Speaker_Class* _m5sound;
    uint8_t _virtual_ch;
    static constexpr size_t buf_count = 3;
    static constexpr size_t buf_size = 1024; // 512 stereo frames
    int16_t _buffer[buf_count][buf_size];
    std::atomic<bool> _busy[buf_count];
    size_t _buffer_index = 0;
    size_t _index = 0;

    // Bounded wait: never hang the main loop if a release callback is lost.
    void waitReleased(size_t i) {
        uint32_t start = millis();
        while (_busy[i]) {
            if (millis() - start > 1000) {
                Serial.printf("[AOUT] release timeout idx=%u, forcing\n", (unsigned)i);
                _busy[i] = false;
                break;
            }
            vTaskDelay(1);
        }
    }

    static void bufferReleased(void* args, const void* data, uint8_t) {
        auto* me = static_cast<AudioOutputM5Speaker*>(args);
        for (size_t i = 0; i < buf_count; ++i) {
            if (data == me->_buffer[i]) {
                me->_busy[i] = false;
            }
        }
    }
};

// ---------------------------------------------------------------------------
// AudioFileSourceHTTPS: HTTP/HTTPS streaming with redirect support
// ---------------------------------------------------------------------------
class AudioFileSourceHTTPS : public AudioFileSource {
public:
    AudioFileSourceHTTPS() = default;
    ~AudioFileSourceHTTPS() override { close(); }

    bool open(const char* url) override {
        close();
        if (!url || strlen(url) == 0) return false;

        _isHttps = (strncmp(url, "https://", 8) == 0);
        if (_isHttps) {
            _secClient = new WiFiClientSecure();
            _secClient->setInsecure();
            _http.begin(*_secClient, url);
        } else {
            _plainClient = new WiFiClient();
            _http.begin(*_plainClient, url);
        }

        _http.useHTTP10(true); // no chunked encoding: stream is raw MP3 bytes
        _http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        _http.setRedirectLimit(5);
        _http.setTimeout(12000);
        _http.addHeader("User-Agent", "M5Stack-MP3-Player/1.0");
        _http.addHeader("Accept-Encoding", "identity");

        int code = _http.GET();
        if (code != HTTP_CODE_OK && code != HTTP_CODE_PARTIAL_CONTENT) {
            Serial.printf("[HTTPS] GET failed code=%d url=%s\n", code, url);
            close();
            return false;
        }

        _size = _http.getSize(); // -1 if chunked
        _pos = 0;
        _stream = _http.getStreamPtr();
        _opened = (_stream != nullptr);
        return _opened;
    }

    // Never blocks: returns only what has already arrived. Used by
    // AudioFileSourceBuffer::fill(), which runs on every main-loop pass.
    uint32_t readNonBlock(void* data, uint32_t len) override {
        if (!_opened || !_stream) return 0;
        if (_size > 0 && _pos >= (uint32_t)_size) return 0;
        int avail = _stream->available();
        if (avail <= 0) return 0;
        uint32_t toRead = min((uint32_t)avail, len);
        int readBytes = _stream->readBytes(reinterpret_cast<uint8_t*>(data), toRead);
        if (readBytes > 0) {
            _pos += readBytes;
            return (uint32_t)readBytes;
        }
        return 0;
    }

    // Blocking read (decoder starved): wait briefly for data, then give up.
    uint32_t read(void* data, uint32_t len) override {
        if (!_opened || !_stream) return 0;
        if (_size > 0 && _pos >= (uint32_t)_size) return 0;

        uint32_t waitStart = millis();
        while (_stream->available() == 0) {
            if (!_http.connected()) {
                return 0;
            }
            if (millis() - waitStart > 3000) {
                return 0;
            }
            delay(2);
        }

        int avail = _stream->available();
        uint32_t toRead = min((uint32_t)avail, len);
        int readBytes = _stream->readBytes(reinterpret_cast<uint8_t*>(data), toRead);
        if (readBytes > 0) {
            _pos += readBytes;
            return (uint32_t)readBytes;
        }
        return 0;
    }

    bool seek(int32_t pos, int dir) override {
        (void)pos;
        (void)dir;
        return false;
    }

    bool close() override {
        _opened = false;
        _stream = nullptr;
        _http.end();
        if (_secClient) {
            delete _secClient;
            _secClient = nullptr;
        }
        if (_plainClient) {
            delete _plainClient;
            _plainClient = nullptr;
        }
        return true;
    }

    bool isOpen() override { return _opened; }
    uint32_t getSize() override { return (_size > 0) ? (uint32_t)_size : 0; }
    uint32_t getPos() override { return _pos; }

private:
    HTTPClient _http;
    WiFiClientSecure* _secClient = nullptr;
    WiFiClient* _plainClient = nullptr;
    WiFiClient* _stream = nullptr;
    bool _isHttps = false;
    bool _opened = false;
    int _size = -1;
    uint32_t _pos = 0;
};

// ---------------------------------------------------------------------------
// Global audio pipeline objects
// ---------------------------------------------------------------------------
static AudioGeneratorMP3* s_mp3 = nullptr;
static AudioFileSource* s_file = nullptr;
static AudioFileSourceID3* s_id3 = nullptr;
static AudioFileSourceBuffer* s_buff = nullptr;
static AudioOutputM5Speaker* s_out = nullptr;

void AudioPlayer::begin() {
    // Start speaker explicitly so the board-specific codec (ES8311 on
    // Cardputer-Adv) is enabled before the first buffer is queued.
    M5.Speaker.begin();
    // Freeze watchdog: if the main loop stops advancing for 2 s, draw the last
    // audio stage on the screen (no serial monitor needed).
    xTaskCreatePinnedToCore([](void*) {
        uint32_t last = g_mainIter, lastChange = millis();
        bool shown = false;
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(250));
            uint32_t now = g_mainIter;
            if (now != last) { last = now; lastChange = millis(); shown = false; continue; }
            if (!shown && s_stage != 0 && millis() - lastChange > 2000) {
                shown = true;
                Serial.printf("[FREEZE] stage=%d spk=%d heap=%u\n", (int)s_stage, (int)M5.Speaker.isPlaying(0), (unsigned)ESP.getFreeHeap());
                M5.Display.fillRect(0, 0, 240, 40, TFT_RED);
                M5.Display.setTextColor(TFT_WHITE, TFT_RED);
                M5.Display.setTextSize(1);
                M5.Display.setCursor(2, 2);
                M5.Display.printf("FREEZE stage=%d spk=%d heap=%u", (int)s_stage,
                                  (int)M5.Speaker.isPlaying(0), (unsigned)ESP.getFreeHeap());
                M5.Display.setCursor(2, 14);
                M5.Display.printf("stages: 1-9 start, 30-32 flush, 40 decode");
            }
        }
    }, "frzwd", 4096, nullptr, 1, nullptr, 0);
    if (!s_out) {
        s_out = new AudioOutputM5Speaker(&M5.Speaker, 0);
        s_out->setup();
    }
    setVolume(DEFAULT_VOLUME);

    initSD();
    if (_sdAvailable) {
        refreshOfflineList();
    }
}

// FSPI (SPI2) is what M5's own Cardputer SD example uses; HSPI (SPI3) is the
// bus the display driver uses, so keep it only as a fallback.
static SPIClass s_sdSPIf(FSPI);
static SPIClass s_sdSPIh(HSPI);

bool AudioPlayer::initSD() {
    static const uint8_t speedsMHz[] = {20, 10, 4};
    SPIClass* buses[] = {&s_sdSPIf, &s_sdSPIh};
    const char* busNames[] = {"FSPI", "HSPI"};
    for (int bi = 0; bi < 2; ++bi) {
        SPIClass* bus = buses[bi];
        bus->begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
        for (uint8_t mhz : speedsMHz) {
            delay(50);
            if (sd.begin(SdSpiConfig(SD_CS_PIN, DEDICATED_SPI, SD_SCK_MHZ(mhz), bus))) {
                Serial.printf("[SD] OK on %s at %u MHz\n", busNames[bi], (unsigned)mhz);
                _sdAvailable = true;
                if (!sd.exists(MUSIC_DIR)) {
                    sd.mkdir(MUSIC_DIR);
                }
                return true;
            }
            Serial.printf("[SD] fail %s %u MHz err=0x%02X,0x%02X\n", busNames[bi], (unsigned)mhz,
                          (unsigned)sd.sdErrorCode(), (unsigned)sd.sdErrorData());
        }
        bus->end();
    }
    _sdAvailable = false;
    return false;
}

void AudioPlayer::setVolume(uint8_t percent) {
    if (percent > 100) percent = 100;
    _volume = percent;
    uint8_t raw = (uint8_t)((uint16_t)percent * 255 / 100);
    M5.Speaker.setVolume(raw);
}

void AudioPlayer::cleanupAudio() {
    if (s_mp3) {
        if (s_mp3->isRunning()) s_mp3->stop();
        delete s_mp3;
        s_mp3 = nullptr;
    }
    if (s_buff) {
        s_buff->close();
        delete s_buff;
        s_buff = nullptr;
    }
    if (s_id3) {
        s_id3->close();
        delete s_id3;
        s_id3 = nullptr;
    }
    if (s_file) {
        s_file->close();
        delete s_file;
        s_file = nullptr;
    }
    if (s_out) {
        s_out->stop();
    }
}

bool AudioPlayer::playSD(const String& path, const String& displayTitle) {
    s_stage = 1;
    stop();
    s_stage = 2;
    Serial.printf("[AP] playSD path=%s\n", path.c_str());
    if (!_sdAvailable && !initSD()) {
        _lastError = "SD card tidak terdeteksi";
        _state = PlayerState::ERROR;
        Serial.println("[AP] SD not available");
        return false;
    }
    if (!sd.exists(path.c_str())) {
        _lastError = "File tidak ditemukan: " + path;
        _state = PlayerState::ERROR;
        Serial.println("[AP] file missing");
        return false;
    }

    s_stage = 3;
    s_file = new AudioFileSourceSdFat(path.c_str());
    s_stage = 4;
    if (!s_file->isOpen()) {
        cleanupAudio();
        _lastError = "Gagal buka file di SD";
        _state = PlayerState::ERROR;
        Serial.println("[AP] source open failed");
        return false;
    }
    s_stage = 5;
    s_id3 = new AudioFileSourceID3(s_file);
    s_stage = 6;
    s_mp3 = new AudioGeneratorMP3();

    if (!s_mp3->begin(s_id3, s_out)) {
        cleanupAudio();
        _lastError = "Gagal decode MP3";
        _state = PlayerState::ERROR;
        Serial.println("[AP] mp3 begin failed");
        return false;
    }
    s_stage = 7;
    Serial.printf("[AP] mp3 begin OK size=%u heap=%u\n", (unsigned)s_file->getSize(), (unsigned)ESP.getFreeHeap());

    _isOnline = false;
    _playStartMs = millis();
    _currentSource = path;
    _currentTitle = displayTitle.isEmpty() ? path.substring(path.lastIndexOf('/') + 1) : displayTitle;
    _lastError = "";
    _state = PlayerState::PLAYING;
    return true;
}

bool AudioPlayer::playURL(const String& url, const String& displayTitle) {
    stop();
    Serial.printf("[AP] playURL url=%s\n", url.c_str());
    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "WiFi belum terhubung";
        _state = PlayerState::ERROR;
        Serial.println("[AP] WiFi not connected");
        return false;
    }

    auto* httpsSrc = new AudioFileSourceHTTPS();
    if (!httpsSrc->open(url.c_str())) {
        delete httpsSrc;
        _lastError = "Gagal membuka stream URL";
        _state = PlayerState::ERROR;
        return false;
    }

    s_file = httpsSrc;
    s_buff = new AudioFileSourceBuffer(s_file, AUDIO_STREAM_BUFFER_SIZE);
    s_mp3 = new AudioGeneratorMP3();

    if (!s_mp3->begin(s_buff, s_out)) {
        cleanupAudio();
        _lastError = "Format bukan MP3 valid";
        _state = PlayerState::ERROR;
        Serial.println("[AP] url mp3 begin failed");
        return false;
    }
    Serial.printf("[AP] url mp3 begin OK size=%u heap=%u\n", (unsigned)s_file->getSize(), (unsigned)ESP.getFreeHeap());

    _isOnline = true;
    _playStartMs = millis();
    _currentOfflineIdx = -1;
    _currentSource = url;
    _currentTitle = displayTitle.isEmpty() ? url : displayTitle;
    _lastError = "";
    _state = PlayerState::PLAYING;
    return true;
}

void AudioPlayer::pauseResume() {
    if (_state == PlayerState::PLAYING) {
        _state = PlayerState::PAUSED;
        // Drain queued buffers without cutting them, so release callbacks
        // stay in sync and playback can resume cleanly.
        if (s_out) s_out->stop();
    } else if (_state == PlayerState::PAUSED && s_mp3) {
        _state = PlayerState::PLAYING;
    }
}

void AudioPlayer::stop() {
    cleanupAudio();
    _state = PlayerState::STOPPED;
}

void AudioPlayer::loop() {
    if (_state != PlayerState::PLAYING || !s_mp3) return;

    if (s_mp3->isRunning()) {
        s_stage = 40;
        bool stillPlaying = s_mp3->loop();
        s_stage = 41;
        if (!stillPlaying) {
            Serial.printf("[AP] loop ended elapsed=%lu error='%s'\n", (unsigned long)(millis() - _playStartMs), _lastError.c_str());
            if (s_file) {
                Serial.printf("[AP] source pos=%u size=%u\n", (unsigned)s_file->getPos(), (unsigned)s_file->getSize());
            }
            bool wasOffline = !_isOnline;
            uint32_t elapsed = millis() - _playStartMs;
            stop();
            if (elapsed < 1500) {
                _lastError = "Gagal putar (cek format MP3)";
                _state = PlayerState::ERROR;
            } else if (wasOffline && _offlineTracks.size() > 1) {
                playNextOffline();
            }
        }
    } else {
        stop();
    }
}

void AudioPlayer::refreshOfflineList() {
    _offlineTracks.clear();
    if (!_sdAvailable) return;

    FsFile root = sd.open(MUSIC_DIR);
    if (!root || !root.isDir()) return;

    char nameBuf[128];
    FsFile file = root.openNextFile();
    while (file) {
        if (!file.isDir()) {
            file.getName(nameBuf, sizeof(nameBuf));
            String baseName = String(nameBuf);
            String lower = baseName;
            lower.toLowerCase();
            if (lower.endsWith(".mp3")) {
                String fullPath = String(MUSIC_DIR) + "/" + baseName;
                _offlineTracks.push_back({baseName, fullPath, file.fileSize()});
            }
        }
        file.close();
        file = root.openNextFile();
    }
    root.close();
}

bool AudioPlayer::playOfflineIndex(int index) {
    if (index < 0 || index >= (int)_offlineTracks.size()) return false;
    _currentOfflineIdx = index;
    return playSD(_offlineTracks[index].path, _offlineTracks[index].name);
}

bool AudioPlayer::playNextOffline() {
    if (_offlineTracks.empty()) return false;
    int next = (_currentOfflineIdx + 1) % (int)_offlineTracks.size();
    return playOfflineIndex(next);
}

bool AudioPlayer::playPrevOffline() {
    if (_offlineTracks.empty()) return false;
    int prev = (_currentOfflineIdx <= 0) ? ((int)_offlineTracks.size() - 1) : (_currentOfflineIdx - 1);
    return playOfflineIndex(prev);
}

bool AudioPlayer::deleteOfflineIndex(int index) {
    if (index < 0 || index >= (int)_offlineTracks.size()) return false;
    String path = _offlineTracks[index].path;
    if (!_isOnline && _currentSource == path) {
        stop();
    }
    bool ok = sd.remove(path.c_str());
    refreshOfflineList();
    return ok;
}

uint64_t AudioPlayer::getSDFreeMB() const {
    if (!_sdAvailable || !sd.vol()) return 0;
    uint64_t freeClusters = (uint64_t)sd.vol()->freeClusterCount();
    uint64_t spc = (uint64_t)sd.vol()->sectorsPerCluster();
    return (freeClusters * spc * 512ULL) / (1024ULL * 1024ULL);
}
