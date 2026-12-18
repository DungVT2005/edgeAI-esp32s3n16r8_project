#ifndef INMP441_SENSOR_H
#define INMP441_SENSOR_H

#include <Arduino.h>
#include "SignalFilters.h"

struct AudioFeatures {
    bool sensorReady;
    bool voiceActive;     // true khi am luong vuot nguong on nen (Adaptive VAD)
    float rmsDb;          // Muc am luong da loc Kalman (dBFS, tu -60 den 0 dB)
    float noiseFloorDb;   // Muc on nen tu hoc cua phong
    float zcr;            // Zero-Crossing Rate (0.0 -> 1.0)
    float bandLow;        // Nang luong dai tram (~250 Hz)
    float bandMidLow;     // Nang luong dai trung tram (~700 Hz - giong noi)
    float bandMidHigh;    // Nang luong dai trung cao (~1600 Hz - giong noi)
    float bandHigh;       // Nang luong dai cao (~3200 Hz - vo tay / on)
};

class Inmp441Sensor {
public:
    Inmp441Sensor(uint8_t sckPin, uint8_t wsPin, uint8_t sdPin);
    bool begin();
    bool isReady() const { return _ready; }

    // Doc 1 khung 256 mau @ 16kHz (~16ms), chay bo loc DSP & rut 6 dac trung am thanh
    bool readAndProcess(AudioFeatures& outFeatures);
    void sleep();

private:
    float goertzelMagnitude(const float* samples, size_t count, float targetFreqHz, float sampleRateHz);

    uint8_t _sckPin;
    uint8_t _wsPin;
    uint8_t _sdPin;
    bool _ready;

    // Chuoi bo loc DSP cho am thanh
    DcBlocker _dcBlocker;
    HighPassFilter _hpf;       // Loc thong cao ~100 Hz (cat gio/u tram)
    LowPassFilter _lpf;        // Loc thong thap ~4 kHz (giu dai giong noi)
    MovingAverageFilter<4> _dbMa;
    KalmanFilter1D _dbKalman;
    LowPassFilter _noiseFloorLpf;

    static constexpr size_t FRAME_SAMPLES = 256;
    static constexpr int SAMPLE_RATE_HZ = 16000;
    int32_t _rawBuf[FRAME_SAMPLES];
    float _filtBuf[FRAME_SAMPLES];
};

#endif // INMP441_SENSOR_H
