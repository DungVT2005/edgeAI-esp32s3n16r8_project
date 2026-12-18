#include "Max30102Sensor.h"
#include <math.h>

static constexpr uint32_t FINGER_IR_THRESHOLD  = 50000; // Nguong phat hien dat ngon tay
static constexpr uint32_t MIN_BEAT_INTERVAL_MS = 300;   // Toi da 200 BPM (chong dem dup)
static constexpr uint32_t MAX_BEAT_INTERVAL_MS = 1500;  // Toi thieu 40 BPM
static constexpr uint32_t WARMUP_SAMPLES       = 150;   // Bo qua ~1.5s dau (150 mau @ 100Hz) de bo loc DC/AC on dinh
static constexpr uint8_t  MIN_VALID_BEATS      = 4;     // Can du 4 nhip hop le moi hien thi & gui MQTT

Max30102Sensor::Max30102Sensor()
    : _ready(false),
      _reading{false, false, false, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
      _dcIrFilter(0.02f),
      _dcRedFilter(0.02f),
      _acIrBlocker(0.95f),
      _acRedBlocker(0.95f),
      _acIrLpf(0.25f),
      _acRedLpf(0.25f),
      _prevFilteredIr(0.0f),
      _prevPrevFilteredIr(0.0f),
      _adaptiveThreshold(20.0f),
      _irAcPeakMax(0.0f),
      _irAcPeakMin(0.0f),
      _redAcPeakMax(0.0f),
      _redAcPeakMin(0.0f),
      _lastBeatMs(0),
      _ibiIndex(0),
      _ibiCount(0),
      _bpmKalman(0.6f, 6.0f, 2.0f),
      _spo2Kalman(0.15f, 2.5f, 1.0f),
      _fingerSampleCount(0),
      _validBeatCount(0) {
    for (size_t i = 0; i < IBI_WINDOW; ++i) {
        _ibiBuf[i] = 0.0f;
    }
}

bool Max30102Sensor::begin(TwoWire& wirePort) {
    if (!_sensor.begin(wirePort, I2C_SPEED_FAST)) {
        Serial.println("[MAX30102] Khong tim thay cam bien tai dia chi 0x57 (SDA=GPIO8, SCL=GPIO9)!");
        Serial.println("[MAX30102] Kiem tra day VCC(3V3), GND, SDA(8), SCL(9). He thong van chay cac nhanh khac.");
        _ready = false;
        _reading.sensorReady = false;
        return false;
    }

    // Cau hinh MAX30102: 100 Hz, LED Red + IR, 411us pulse width, 4096 ADC range
    byte ledBrightness = 60;  // 0..255 (~12mA, du manh va khong bao hoa ADC)
    byte sampleAverage = 4;   // Trung binh phan cung 4 mau -> giam nhieu nhiet
    byte ledMode = 2;         // 2 = Red + IR (can ca 2 de tinh SpO2)
    int sampleRate = 400;     // 400 / 4 average = 100 Hz hieu dung
    int pulseWidth = 411;
    int adcRange = 4096;

    _sensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);
    _sensor.setPulseAmplitudeRed(ledBrightness);
    _sensor.setPulseAmplitudeIR(ledBrightness);
    _sensor.setPulseAmplitudeGreen(0);

    _ready = true;
    _reading.sensorReady = true;
    resetFilters();
    Serial.println("[MAX30102] Da khoi tao thanh cong tai 0x57 (100Hz, Red+IR, DSP 5 tang)");
    return true;
}

void Max30102Sensor::sleep() {
    if (!_ready) return;
    _sensor.setPulseAmplitudeRed(0);
    _sensor.setPulseAmplitudeIR(0);
    _sensor.setPulseAmplitudeGreen(0);
    _sensor.shutDown();
    _ready = false;
    Serial.println("[MAX30102] Da tat LED & chuyen sang che do Shutdown.");
}

void Max30102Sensor::resetFilters() {
    _dcIrFilter.reset();
    _dcRedFilter.reset();
    _acIrBlocker.reset();
    _acRedBlocker.reset();
    _acIrLpf.reset();
    _acRedLpf.reset();
    _irMa.reset();
    _redMa.reset();
    _bpmKalman.reset();
    _spo2Kalman.reset();
    _bpmMa.reset();

    _prevFilteredIr = 0.0f;
    _prevPrevFilteredIr = 0.0f;
    _adaptiveThreshold = 20.0f;
    _irAcPeakMax = 0.0f;
    _irAcPeakMin = 0.0f;
    _redAcPeakMax = 0.0f;
    _redAcPeakMin = 0.0f;
    _lastBeatMs = 0;
    _ibiIndex = 0;
    _ibiCount = 0;
    _fingerSampleCount = 0;
    _validBeatCount = 0;

    _reading.fingerDetected = false;
    _reading.stabilized = false;
    _reading.warmupBeats = 0;
    _reading.bpm = 0.0f;
    _reading.spo2 = 0.0f;
    _reading.hrvRmssd = 0.0f;
    _reading.perfusionIndex = 0.0f;
    _reading.peakStability = 0.0f;
}

bool Max30102Sensor::update() {
    if (!_ready) {
        return false;
    }

    _sensor.check();
    bool gotSample = false;

    while (_sensor.available()) {
        uint32_t red = _sensor.getFIFORed();
        uint32_t ir  = _sensor.getFIFOIR();
        _sensor.nextSample();

        processSample(red, ir, millis());
        gotSample = true;
    }
    return gotSample;
}

void Max30102Sensor::processSample(uint32_t red, uint32_t ir, uint32_t nowMs) {
    _reading.rawIr = ir;
    _reading.rawRed = red;

    // Tang 1: Tim nguong phat hien dat ngon tay
    if (ir < FINGER_IR_THRESHOLD) {
        if (_reading.fingerDetected) {
            resetFilters();
        }
        return;
    }

    if (!_reading.fingerDetected) {
        _reading.fingerDetected = true;
        _lastBeatMs = nowMs;
    }

    // Tang 2: Tach nen DC (LPF cham) va song mach dap AC (DC Blocker ~0.5Hz)
    float dcIr  = _dcIrFilter.update(static_cast<float>(ir));
    float dcRed = _dcRedFilter.update(static_cast<float>(red));

    // Dao dau song AC vi mau bom vao ngon tay lam tang hap thu anh sang (IR giam -> dinh mach)
    float acIr  = -_acIrBlocker.update(static_cast<float>(ir));
    float acRed = -_acRedBlocker.update(static_cast<float>(red));

    // Tang 3: Loc thong thap (~4Hz) + Trung binh truot 4 mau cat nhieu 50Hz / rung nhe
    float filtIr  = _irMa.update(_acIrLpf.update(acIr));
    float filtRed = _redMa.update(_acRedLpf.update(acRed));

    // Bo qua ~1.5 giay dau (150 mau) cho bo loc DC/AC/LPF het soc bac thang khi vua dat tay
    _fingerSampleCount++;
    if (_fingerSampleCount < WARMUP_SAMPLES) {
        _prevPrevFilteredIr = _prevFilteredIr;
        _prevFilteredIr = filtIr;
        _lastBeatMs = nowMs;
        return;
    }

    // Theo doi bien do dinh-day (peak-to-peak) trong moi chu ky nhip de tinh SpO2 & PI
    if (filtIr > _irAcPeakMax) _irAcPeakMax = filtIr;
    if (filtIr < _irAcPeakMin) _irAcPeakMin = filtIr;
    if (filtRed > _redAcPeakMax) _redAcPeakMax = filtRed;
    if (filtRed < _redAcPeakMin) _redAcPeakMin = filtRed;

    // Tang 4: Tim dinh song AC theo nguong dong (Adaptive Peak Threshold)
    bool isLocalPeak = (_prevFilteredIr > _prevPrevFilteredIr) && (_prevFilteredIr > filtIr);
    uint32_t dt = nowMs - _lastBeatMs;

    if (isLocalPeak && _prevFilteredIr > _adaptiveThreshold && dt >= MIN_BEAT_INTERVAL_MS) {
        // Cap nhat nguong dong = 55% dinh gan nhat (co gioi han san 15.0 de tranh nhieu nen)
        _adaptiveThreshold = max(15.0f, 0.55f * _prevFilteredIr + 0.45f * _adaptiveThreshold);

        if (dt <= MAX_BEAT_INTERVAL_MS) {
            float ibiMs = static_cast<float>(dt);
            float rawBpm = 60000.0f / ibiMs;

            if (rawBpm >= 45.0f && rawBpm <= 190.0f) {
                // Tang 5: Loc Kalman 1D + Trung binh truot cho BPM
                float kalmanBpm = _bpmKalman.update(rawBpm);
                _reading.bpm = _bpmMa.update(kalmanBpm);

                // Cap nhat HRV (RMSSD) & Peak Stability
                updateHrvAndStability(ibiMs);

                // Tinh Perfusion Index (PI %) va SpO2 tu ty so (AC_red/DC_red) / (AC_ir/DC_ir)
                float acIrAmp  = _irAcPeakMax - _irAcPeakMin;
                float acRedAmp = _redAcPeakMax - _redAcPeakMin;

                if (dcIr > 1000.0f && dcRed > 1000.0f && acIrAmp > 1.0f) {
                    _reading.perfusionIndex = (acIrAmp / dcIr) * 100.0f;

                    float ratio = (acRedAmp / dcRed) / (acIrAmp / dcIr);
                    float rawSpo2 = 110.0f - 25.0f * ratio;
                    rawSpo2 = constrain(rawSpo2, 70.0f, 100.0f);
                    _reading.spo2 = _spo2Kalman.update(rawSpo2);
                }

                // Chi bat co stabilized khi da co du 4 nhip hop le de bo qua gia tri nhieu luc dau
                if (_validBeatCount < MIN_VALID_BEATS) {
                    _validBeatCount++;
                }
                _reading.warmupBeats = _validBeatCount;
                if (_validBeatCount >= MIN_VALID_BEATS) {
                    _reading.stabilized = true;
                }
            }
        }

        // Reset bien do cho chu ky nhip tiep theo
        _lastBeatMs = nowMs;
        _irAcPeakMax = 0.0f;
        _irAcPeakMin = 0.0f;
        _redAcPeakMax = 0.0f;
        _redAcPeakMin = 0.0f;
    } else if (dt > MAX_BEAT_INTERVAL_MS) {
        // Neu qua lau khong thay dinh -> ha dan nguong dong de bat lai nhip
        _adaptiveThreshold = max(15.0f, _adaptiveThreshold * 0.995f);
    }

    _prevPrevFilteredIr = _prevFilteredIr;
    _prevFilteredIr = filtIr;
}

void Max30102Sensor::updateHrvAndStability(float ibiMs) {
    _ibiBuf[_ibiIndex] = ibiMs;
    _ibiIndex = (_ibiIndex + 1) % IBI_WINDOW;
    if (_ibiCount < IBI_WINDOW) {
        _ibiCount++;
    }

    if (_ibiCount < 3) {
        return;
    }

    // Tinh trung binh va do lech chuan (Peak Stability)
    float mean = 0.0f;
    for (size_t i = 0; i < _ibiCount; ++i) {
        mean += _ibiBuf[i];
    }
    mean /= static_cast<float>(_ibiCount);

    float varSum = 0.0f;
    for (size_t i = 0; i < _ibiCount; ++i) {
        float diff = _ibiBuf[i] - mean;
        varSum += diff * diff;
    }
    _reading.peakStability = sqrtf(varSum / static_cast<float>(_ibiCount));

    // Tinh RMSSD (can bac hai trung binh binh phuong hieu 2 IBI lien tiep)
    float sqDiffSum = 0.0f;
    size_t pairs = _ibiCount - 1;
    for (size_t i = 1; i < _ibiCount; ++i) {
        size_t prevIdx = (_ibiIndex + IBI_WINDOW - _ibiCount + i - 1) % IBI_WINDOW;
        size_t currIdx = (_ibiIndex + IBI_WINDOW - _ibiCount + i) % IBI_WINDOW;
        float d = _ibiBuf[currIdx] - _ibiBuf[prevIdx];
        sqDiffSum += d * d;
    }
    _reading.hrvRmssd = sqrtf(sqDiffSum / static_cast<float>(pairs));
}
