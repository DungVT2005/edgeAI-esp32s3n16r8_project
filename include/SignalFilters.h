#ifndef SIGNAL_FILTERS_H
#define SIGNAL_FILTERS_H

#include <Arduino.h>

// ============================================================
// 1. DC Blocker / High-Pass Filter (Loai bo thanh phan DC, giu song AC)
//    y[n] = x[n] - x[n-1] + alpha * y[n-1]
// ============================================================
class DcBlocker {
public:
    explicit DcBlocker(float alpha = 0.95f);
    void reset();
    float update(float x);

private:
    float _alpha;
    float _prevX;
    float _prevY;
    bool _initialized;
};

// ============================================================
// 2. Low-Pass Filter bac 1 (Loc thong thap EMA: giu tan so thap, cat nhieu cao tan)
//    y[n] = alpha * x[n] + (1 - alpha) * y[n-1]
// ============================================================
class LowPassFilter {
public:
    explicit LowPassFilter(float alpha = 0.25f);
    void reset();
    float update(float x);
    float value() const { return _y; }

private:
    float _alpha;
    float _y;
    bool _initialized;
};

// ============================================================
// 3. High-Pass Filter bac 1 (Loc thong cao: cat tan so thap / nhieu troi nen)
//    y[n] = alpha * (y[n-1] + x[n] - x[n-1])
// ============================================================
class HighPassFilter {
public:
    explicit HighPassFilter(float alpha = 0.95f);
    void reset();
    float update(float x);

private:
    float _alpha;
    float _prevX;
    float _prevY;
    bool _initialized;
};

// ============================================================
// 4. Moving Average Filter (Tinh trung binh truot N mau)
// ============================================================
template <size_t N>
class MovingAverageFilter {
public:
    MovingAverageFilter() { reset(); }

    void reset() {
        _sum = 0.0f;
        _index = 0;
        _count = 0;
        for (size_t i = 0; i < N; ++i) {
            _buf[i] = 0.0f;
        }
    }

    float update(float x) {
        if (_count < N) {
            _buf[_index] = x;
            _sum += x;
            _count++;
        } else {
            _sum -= _buf[_index];
            _buf[_index] = x;
            _sum += x;
        }
        _index = (_index + 1) % N;
        return _sum / static_cast<float>(_count);
    }

private:
    float _buf[N];
    float _sum;
    size_t _index;
    size_t _count;
};

// ============================================================
// 5. Kalman Filter 1D (Lam muot tin hieu dau ra BPM / SpO2 / dB)
// ============================================================
class KalmanFilter1D {
public:
    KalmanFilter1D(float processNoiseQ = 0.5f, float measurementNoiseR = 4.0f, float initialP = 1.0f);
    void reset(float initialValue = 0.0f);
    float update(float measurement);
    float value() const { return _x; }

private:
    float _q;
    float _r;
    float _p;
    float _initialP;
    float _x;
    bool _initialized;
};

#endif // SIGNAL_FILTERS_H
