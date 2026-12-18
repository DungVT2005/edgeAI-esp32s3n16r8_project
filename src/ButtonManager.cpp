#include "ButtonManager.h"

ButtonManager::ButtonManager(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs)
    : _pin(pin),
      _debounceMs(debounceMs),
      _longPressMs(longPressMs),
      _lastStableState(HIGH),
      _lastReading(HIGH),
      _lastDebounceTime(0),
      _pressStartTime(0),
      _longPressHandled(false) {}

void ButtonManager::begin() {
    pinMode(_pin, INPUT_PULLUP);
}

ButtonEvent ButtonManager::update() {
    int reading = digitalRead(_pin);
    uint32_t now = millis();

    if (reading != _lastReading) {
        _lastDebounceTime = now;
    }

    ButtonEvent event = ButtonEvent::NONE;

    if ((now - _lastDebounceTime) > _debounceMs) {
        if (reading != _lastStableState) {
            _lastStableState = reading;

            if (_lastStableState == LOW) {
                // Bat dau nhan nut
                _pressStartTime = now;
                _longPressHandled = false;
            } else {
                // Nha nut: neu chua kich hoat long press thi la short press
                if (!_longPressHandled) {
                    event = ButtonEvent::SHORT_PRESS;
                }
            }
        } else if (_lastStableState == LOW && !_longPressHandled) {
            // Dang giu nut du lau -> kich hoat long press
            if ((now - _pressStartTime) >= _longPressMs) {
                _longPressHandled = true;
                event = ButtonEvent::LONG_PRESS;
            }
        }
    }

    _lastReading = reading;
    return event;
}

bool ButtonManager::wasPressed() {
    return update() == ButtonEvent::SHORT_PRESS;
}
