#pragma once
#include <Arduino.h>
#include <vector>

struct OfflineTrack {
    String name;
    String path;
    uint64_t size;
};

enum class PlayerState {
    STOPPED,
    PLAYING,
    PAUSED,
    ERROR
};

class AudioPlayer {
public:
    void begin();
    void loop();

    bool playSD(const String& path, const String& displayTitle = "");
    bool playURL(const String& url, const String& displayTitle = "");
    void pauseResume();
    void stop();

    void setVolume(uint8_t percent); // 0 - 100
    uint8_t getVolume() const { return _volume; }

    PlayerState getState() const { return _state; }
    bool isPlaying() const { return _state == PlayerState::PLAYING; }
    bool isPaused() const { return _state == PlayerState::PAUSED; }
    bool isOnlineStream() const { return _isOnline; }

    String getCurrentTitle() const { return _currentTitle; }
    String getCurrentSource() const { return _currentSource; }
    String getLastError() const { return _lastError; }

    // Offline SD library
    bool isSDAvailable() const { return _sdAvailable; }
    bool initSD();
    void refreshOfflineList();
    const std::vector<OfflineTrack>& getOfflineTracks() const { return _offlineTracks; }
    bool playOfflineIndex(int index);
    bool playNextOffline();
    bool playPrevOffline();
    bool deleteOfflineIndex(int index);
    int getCurrentOfflineIndex() const { return _currentOfflineIdx; }
    uint64_t getSDFreeMB() const;

private:
    bool _sdAvailable = false;
    PlayerState _state = PlayerState::STOPPED;
    bool _isOnline = false;
    uint8_t _volume = 80;
    String _currentTitle;
    String _currentSource;
    String _lastError;

    std::vector<OfflineTrack> _offlineTracks;
    int _currentOfflineIdx = -1;
    uint32_t _playStartMs = 0;

    void cleanupAudio();
};

extern AudioPlayer audioPlayer;
