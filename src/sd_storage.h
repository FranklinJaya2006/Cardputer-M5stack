#pragma once
#include <Arduino.h>
#include <SdFat.h>
#include <AudioFileSource.h>

// Unified SdFs supports FAT16, FAT32, and exFAT (64GB+)
extern SdFs sd;

class AudioFileSourceSdFat : public AudioFileSource {
public:
    AudioFileSourceSdFat() = default;
    explicit AudioFileSourceSdFat(const char* filename) { open(filename); }
    ~AudioFileSourceSdFat() override { close(); }

    bool open(const char* filename) override {
        close();
        if (!filename) return false;
        _file = sd.open(filename, O_RDONLY);
        return _file.isOpen();
    }

    uint32_t read(void* data, uint32_t len) override {
        if (!_file.isOpen()) return 0;
        int n = _file.read(data, len);
        return (n > 0) ? (uint32_t)n : 0;
    }

    bool seek(int32_t pos, int dir) override {
        if (!_file.isOpen()) return false;
        if (dir == SEEK_SET) return _file.seekSet((uint64_t)pos);
        if (dir == SEEK_CUR) return _file.seekCur((int64_t)pos);
        if (dir == SEEK_END) return _file.seekEnd((int64_t)pos);
        return false;
    }

    bool close() override {
        if (_file.isOpen()) {
            _file.close();
        }
        return true;
    }

    bool isOpen() override { return _file.isOpen(); }
    uint32_t getSize() override { return _file.isOpen() ? (uint32_t)_file.fileSize() : 0; }
    uint32_t getPos() override { return _file.isOpen() ? (uint32_t)_file.curPosition() : 0; }

private:
    FsFile _file;
};
