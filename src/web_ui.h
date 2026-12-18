#pragma once
#include <Arduino.h>
#include <functional>

class WebUI {
public:
    void begin();
    void loop();

    // Optional callback so the Core2 screen can refresh when WebUI changes state
    void setOnStateChange(std::function<void()> cb) { _onStateChange = cb; }

private:
    bool _started = false;
    std::function<void()> _onStateChange;

    void notifyChange() {
        if (_onStateChange) _onStateChange();
    }
};

extern WebUI webUI;
