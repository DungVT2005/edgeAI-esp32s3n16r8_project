#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

#include <Arduino.h>

enum class ButtonEvent : uint8_t {
    NONE = 0,
    SHORT_PRESS = 1,
    LONG_PRESS_3S = 2,
    LONG_PRESS_5S = 3
};

class ButtonManager {
public:
    explicit ButtonManager(uint8_t pin,
                           uint32_t debounceMs = 60,
                           uint32_t longPress3sMs = 3000,
                           uint32_t longPress5sMs = 5000,
                           uint32_t cooldownMs = 250);
    void begin();
    ButtonEvent update();
    bool wasPressed();

private:
    uint8_t _pin;
    uint32_t _debounceMs;
    uint32_t _longPress3sMs;
    uint32_t _longPress5sMs;
    uint32_t _cooldownMs;

    int _lastStableState;
    int _lastReading;
    uint8_t _stableCount;
    uint32_t _lastDebounceTime;
    uint32_t _pressStartTime;
    uint32_t _cooldownUntil;
    bool _long3sHandled;
    bool _long5sHandled;
    bool _waitForReleaseAfterBoot;
};

#endif // BUTTON_MANAGER_H
