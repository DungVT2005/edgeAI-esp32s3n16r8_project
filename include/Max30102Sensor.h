#ifndef MAX30102_SENSOR_H
#define MAX30102_SENSOR_H

#include <Arduino.h>
#include <Wire.h>
#include <MAX30105.h>
#include "SignalFilters.h"

struct HealthReading {
    bool sensorReady;
    bool fingerDetected;
    bool stabilized;       // true sau khi da qua thoi gian on dinh bo loc + du 4 nhip hop le
    uint8_t warmupBeats;   // So nhip da do duoc trong giai doan on dinh (0..4)
    float bpm;             // Nhip tim da loc Kalman (beats per minute)
    float spo2;            // Nong do oxy mau da loc Kalman (%)
    float hrvRmssd;        // Bien thien nhip tim RMSSD (ms) - chi so stress/thu gian
    float perfusionIndex;  // Chi so tuoi mau PI (%) = 100 * AC_ir / DC_ir
    float peakStability;   // Do on dinh khoang nhip (ms std-dev; cao => rung tay)
    uint32_t rawIr;
    uint32_t rawRed;
};

class Max30102Sensor {
public:
    Max30102Sensor();
    bool begin(TwoWire& wirePort = Wire);
    bool isReady() const { return _ready; }

    // Goi dinh ky ~100Hz (moi 10ms) tren Core 1 (ben trong khoa i2cMutex)
    bool update();
    void sleep();
    HealthReading getReading() const { return _reading; }

private:
    void resetFilters();
    void processSample(uint32_t red, uint32_t ir, uint32_t nowMs);
    void updateHrvAndStability(float ibiMs);

    MAX30105 _sensor;
    bool _ready;
    HealthReading _reading;

    // Tang 2: Tach thanh phan DC (thong thap cuc cham) & AC (DC Blocker ~0.5Hz)
    LowPassFilter _dcIrFilter;
    LowPassFilter _dcRedFilter;
    DcBlocker _acIrBlocker;
    DcBlocker _acRedBlocker;

    // Tang 3: Loc thong thap (~4Hz) + Trung binh truot 4 mau
    LowPassFilter _acIrLpf;
    LowPassFilter _acRedLpf;
    MovingAverageFilter<4> _irMa;
    MovingAverageFilter<4> _redMa;

    // Tang 4: Tim dinh nguong dong (Adaptive Peak Detection) + theo doi bien do AC
    float _prevFilteredIr;
    float _prevPrevFilteredIr;
    float _adaptiveThreshold;
    float _irAcPeakMax;
    float _irAcPeakMin;
    float _redAcPeakMax;
    float _redAcPeakMin;
    uint32_t _lastBeatMs;

    // Bo dem 8 khoang nhip (IBI) gan nhat de tinh HRV (RMSSD) & Peak Stability
    static constexpr size_t IBI_WINDOW = 8;
    float _ibiBuf[IBI_WINDOW];
    size_t _ibiIndex;
    size_t _ibiCount;

    // Tang 5: Bo loc Kalman 1D + Trung binh truot lam muot BPM & SpO2
    KalmanFilter1D _bpmKalman;
    KalmanFilter1D _spo2Kalman;
    MovingAverageFilter<4> _bpmMa;

    // Bo dem bo qua giai doan qua do (warm-up) khi vua dat ngon tay
    uint32_t _fingerSampleCount;
    uint8_t _validBeatCount;
};

#endif // MAX30102_SENSOR_H
