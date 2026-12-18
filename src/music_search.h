#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>

struct SearchResult {
    String title;
    String artist;
    String duration;
    String sizeText;
    uint64_t sizeBytes = 0;
    String url;
    String safeFilename;
    String identifier;
};

using DownloadProgressCb = std::function<void(size_t current, size_t total)>;

class MusicSearch {
public:
    bool searchByTitle(const String& query);
    const std::vector<SearchResult>& getResults() const { return _results; }
    String getLastError() const { return _lastError; }

    bool downloadToSD(const String& url, const String& filename, DownloadProgressCb cb = nullptr);

    static String sanitizeFilename(const String& name);
    static String urlEncode(const String& str);

private:
    std::vector<SearchResult> _results;
    String _lastError;

    void fetchItemMp3s(const String& identifier, const String& itemTitle, const String& creator);
    static String formatDuration(const String& lenStr);
    static String formatSize(uint64_t bytes);
};

extern MusicSearch musicSearch;
