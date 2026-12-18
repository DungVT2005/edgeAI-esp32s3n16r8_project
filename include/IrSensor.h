#ifndef IR_SENSOR_H
#define IR_SENSOR_H

#include <Arduino.h>

class IrSensor {
public:
    explicit IrSensor(uint8_t pin, bool activeLow = true);
    void begin();
    bool isDetected();

private:
    uint8_t _pin;
    bool _activeLow;
};

#endif // IR_SENSOR_H
