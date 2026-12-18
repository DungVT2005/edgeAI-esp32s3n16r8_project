#ifndef DHT_SENSOR_H
#define DHT_SENSOR_H

#include <Arduino.h>
#include <DHT.h>

struct DhtReading {
    float temperature;
    float humidity;
    bool valid;
};

class DhtSensor {
public:
    explicit DhtSensor(uint8_t pin);
    void begin();
    DhtReading read();

private:
    DHT _dht;
};

#endif // DHT_SENSOR_H
