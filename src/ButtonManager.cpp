#include "ButtonManager.h"

static constexpr uint8_t MIN_STABLE_SAMPLES = 3;

ButtonManager::ButtonManager(uint8_t pin,
                             uint32_t debounceMs,
                             uint32_t longPress3sMs,
                             uint32_t longPress5sMs,
                             uint32_t cooldownMs)
    : _pin(pin),
      _debounceMs(debounceMs),
      _longPress3sMs(longPress3sMs),
      _longPress5sMs(longPress5sMs),
      _cooldownMs(cooldownMs),
      _lastStableState(HIGH),
      _lastReading(HIGH),
      _stableCount(0),
      _lastDebounceTime(0),
      _pressStartTime(0),
      _cooldownUntil(0),
      _long3sHandled(false),
      _long5sHandled(false),
      _waitForReleaseAfterBoot(false) {}

void ButtonManager::begin() {
    pinMode(_pin, INPUT_PULLUP);
    int initial = digitalRead(_pin);
    _lastReading = initial;
    _lastStableState = HIGH;
    _stableCount = 0;
    _lastDebounceTime = millis();
    _cooldownUntil = 0;
    _long3sHandled = false;
    _long5sHandled = false;
    // Neu nut dang bi giu luc vua thuc day tu Deep Sleep -> bo qua cho den khi nha nut
    _waitForReleaseAfterBoot = (initial == LOW);
}

ButtonEvent ButtonManager::update() {
    int reading = digitalRead(_pin);
    uint32_t now = millis();

    // Bo qua lan nhan danh thuc sau Deep Sleep cho den khi nut nha han ve HIGH
    if (_waitForReleaseAfterBoot) {
        if (reading == HIGH) {
            if (_lastReading != HIGH) {
                _lastDebounceTime = now;
                _stableCount = 0;
            } else {
                if (_stableCount < MIN_STABLE_SAMPLES) _stableCount++;
                if (_stableCount >= MIN_STABLE_SAMPLES && (now - _lastDebounceTime) >= _debounceMs) {
                    _waitForReleaseAfterBoot = false;
                    _lastStableState = HIGH;
                    _cooldownUntil = now + _cooldownMs;
                }
            }
        } else {
            _stableCount = 0;
            _lastDebounceTime = now;
        }
        _lastReading = reading;
        return ButtonEvent::NONE;
    }

    if (reading != _lastReading) {
        _lastDebounceTime = now;
        _stableCount = 0;
    } else if (_stableCount < MIN_STABLE_SAMPLES) {
        _stableCount++;
    }

    ButtonEvent event = ButtonEvent::NONE;

    // Chi xac nhan trang thai on dinh khi du ca thoi gian debounce VA so mau lien tiep
    if (_stableCount >= MIN_STABLE_SAMPLES && (now - _lastDebounceTime) >= _debounceMs) {
        if (reading != _lastStableState) {
            if (reading == LOW) {
                // Chong nhan nhay dup trong thoi gian cooldown sau khi vua nha nut (an toan khi millis() tran)
                if (static_cast<int32_t>(now - _cooldownUntil) >= 0) {
                    _lastStableState = LOW;
                    _pressStartTime = now;
                    _long3sHandled = false;
                    _long5sHandled = false;
                }
            } else {
                // Nha nut (LOW -> HIGH)
                _lastStableState = HIGH;
                _cooldownUntil = now + _cooldownMs;

                // Chi tinh la SHORT_PRESS neu thoi gian giu < 3 giay va chua kich hoat long press
                uint32_t heldMs = now - _pressStartTime;
                if (!_long3sHandled && !_long5sHandled && heldMs < _longPress3sMs) {
                    event = ButtonEvent::SHORT_PRESS;
                }
            }
        } else if (_lastStableState == LOW) {
            uint32_t heldMs = now - _pressStartTime;
            if (!_long5sHandled && heldMs >= _longPress5sMs) {
                _long5sHandled = true;
                _long3sHandled = true;
                event = ButtonEvent::LONG_PRESS_5S;
            } else if (!_long3sHandled && heldMs >= _longPress3sMs) {
                _long3sHandled = true;
                event = ButtonEvent::LONG_PRESS_3S;
            }
        }
    }

    _lastReading = reading;
    return event;
}

bool ButtonManager::wasPressed() {
    return update() == ButtonEvent::SHORT_PRESS;
}
