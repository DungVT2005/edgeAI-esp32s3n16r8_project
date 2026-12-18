#ifndef LDR_SENSOR_H
#define LDR_SENSOR_H

#include <Arduino.h>

class LdrSensor {
public:
    explicit LdrSensor(uint8_t pin);
    void begin();
    int readRaw();
    int readAveraged(uint8_t samples = 10);

private:
    uint8_t _pin;
};

#endif // LDR_SENSOR_H
