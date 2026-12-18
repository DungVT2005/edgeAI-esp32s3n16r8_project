#include "IrSensor.h"

IrSensor::IrSensor(uint8_t pin, bool activeLow)
    : _pin(pin), _activeLow(activeLow) {}

void IrSensor::begin() {
    pinMode(_pin, INPUT);
}

bool IrSensor::isDetected() {
    int state = digitalRead(_pin);
    return _activeLow ? (state == LOW) : (state == HIGH);
}
