#include "SignalFilters.h"

// ---- DcBlocker ----
DcBlocker::DcBlocker(float alpha)
    : _alpha(alpha), _prevX(0.0f), _prevY(0.0f), _initialized(false) {}

void DcBlocker::reset() {
    _prevX = 0.0f;
    _prevY = 0.0f;
    _initialized = false;
}

float DcBlocker::update(float x) {
    if (!_initialized) {
        _prevX = x;
        _prevY = 0.0f;
        _initialized = true;
        return 0.0f;
    }
    float y = (x - _prevX) + (_alpha * _prevY);
    _prevX = x;
    _prevY = y;
    return y;
}

// ---- LowPassFilter ----
LowPassFilter::LowPassFilter(float alpha)
    : _alpha(alpha), _y(0.0f), _initialized(false) {}

void LowPassFilter::reset() {
    _y = 0.0f;
    _initialized = false;
}

float LowPassFilter::update(float x) {
    if (!_initialized) {
        _y = x;
        _initialized = true;
        return _y;
    }
    _y = (_alpha * x) + ((1.0f - _alpha) * _y);
    return _y;
}

// ---- HighPassFilter ----
HighPassFilter::HighPassFilter(float alpha)
    : _alpha(alpha), _prevX(0.0f), _prevY(0.0f), _initialized(false) {}

void HighPassFilter::reset() {
    _prevX = 0.0f;
    _prevY = 0.0f;
    _initialized = false;
}

float HighPassFilter::update(float x) {
    if (!_initialized) {
        _prevX = x;
        _prevY = 0.0f;
        _initialized = true;
        return 0.0f;
    }
    float y = _alpha * (_prevY + x - _prevX);
    _prevX = x;
    _prevY = y;
    return y;
}

// ---- KalmanFilter1D ----
KalmanFilter1D::KalmanFilter1D(float processNoiseQ, float measurementNoiseR, float initialP)
    : _q(processNoiseQ), _r(measurementNoiseR), _p(initialP), _initialP(initialP),
      _x(0.0f), _initialized(false) {}

void KalmanFilter1D::reset(float initialValue) {
    _x = initialValue;
    _p = _initialP;
    _initialized = false;
}

float KalmanFilter1D::update(float measurement) {
    if (!_initialized) {
        _x = measurement;
        _p = _initialP;
        _initialized = true;
        return _x;
    }

    // Buoc du doan (Predict)
    _p = _p + _q;

    // Buoc cap nhat (Update)
    float k = _p / (_p + _r);
    _x = _x + k * (measurement - _x);
    _p = (1.0f - k) * _p;
    return _x;
}
