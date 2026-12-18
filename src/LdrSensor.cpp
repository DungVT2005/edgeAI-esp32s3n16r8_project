#include "LdrSensor.h"

LdrSensor::LdrSensor(uint8_t pin) : _pin(pin) {}

void LdrSensor::begin() {
    analogReadResolution(12); // ESP32-S3 ADC 12-bit (0..4095)
    pinMode(_pin, INPUT);
}

int LdrSensor::readRaw() {
    return analogRead(_pin);
}

int LdrSensor::readAveraged(uint8_t samples) {
    if (samples == 0) {
        return readRaw();
    }
    long sum = 0;
    for (uint8_t i = 0; i < samples; ++i) {
        sum += analogRead(_pin);
        delay(2);
    }
    return static_cast<int>(sum / samples);
}
