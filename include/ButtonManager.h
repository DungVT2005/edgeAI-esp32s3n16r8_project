#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

#include <Arduino.h>

enum class ButtonEvent : uint8_t {
    NONE = 0,
    SHORT_PRESS = 1,
    LONG_PRESS = 2
};

class ButtonManager {
public:
    explicit ButtonManager(uint8_t pin, uint32_t debounceMs = 50, uint32_t longPressMs = 1000);
    void begin();
    ButtonEvent update();
    bool wasPressed();

private:
    uint8_t _pin;
    uint32_t _debounceMs;
    uint32_t _longPressMs;
    int _lastStableState;
    int _lastReading;
    uint32_t _lastDebounceTime;
    uint32_t _pressStartTime;
    bool _longPressHandled;
};

#endif // BUTTON_MANAGER_H
