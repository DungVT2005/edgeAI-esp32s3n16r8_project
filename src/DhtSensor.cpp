#include "DhtSensor.h"

DhtSensor::DhtSensor(uint8_t pin) : _dht(pin, DHT22) {}

void DhtSensor::begin() {
    _dht.begin();
}

DhtReading DhtSensor::read() {
    float humidity = _dht.readHumidity();
    float temperature = _dht.readTemperature();

    if (isnan(humidity) || isnan(temperature)) {
        return DhtReading{0.0f, 0.0f, false};
    }

    return DhtReading{temperature, humidity, true};
}
