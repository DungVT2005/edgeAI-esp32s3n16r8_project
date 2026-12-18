#include "Inmp441Sensor.h"
#include <driver/i2s.h>
#include <math.h>

static constexpr i2s_port_t I2S_PORT = I2S_NUM_0;
static constexpr float VAD_MARGIN_DB = 6.5f; // Vuot nen on >= 6.5 dB => Co am thanh/giong noi

Inmp441Sensor::Inmp441Sensor(uint8_t sckPin, uint8_t wsPin, uint8_t sdPin)
    : _sckPin(sckPin),
      _wsPin(wsPin),
      _sdPin(sdPin),
      _ready(false),
      _dcBlocker(0.995f),
      _hpf(0.96f),          // ~100 Hz tai 16kHz
      _lpf(0.61f),          // ~4 kHz tai 16kHz
      _dbKalman(0.4f, 3.0f, 1.0f),
      _noiseFloorLpf(0.01f) {}

bool Inmp441Sensor::begin() {
    i2s_config_t i2sConfig = {};
    i2sConfig.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX);
    i2sConfig.sample_rate = SAMPLE_RATE_HZ;
    i2sConfig.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    i2sConfig.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT; // Chan L/R noi GND
    i2sConfig.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    i2sConfig.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    i2sConfig.dma_buf_count = 4;
    i2sConfig.dma_buf_len = FRAME_SAMPLES;
    i2sConfig.use_apll = false;
    i2sConfig.tx_desc_auto_clear = false;
    i2sConfig.fixed_mclk = 0;

    i2s_pin_config_t pinConfig = {};
    pinConfig.bck_io_num = _sckPin;
    pinConfig.ws_io_num = _wsPin;
    pinConfig.data_out_num = I2S_PIN_NO_CHANGE;
    pinConfig.data_in_num = _sdPin;

    esp_err_t err = i2s_driver_install(I2S_PORT, &i2sConfig, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("[INMP441] Loi cai dat driver I2S (err=%d)\n", static_cast<int>(err));
        _ready = false;
        return false;
    }

    err = i2s_set_pin(I2S_PORT, &pinConfig);
    if (err != ESP_OK) {
        Serial.printf("[INMP441] Loi cau hinh chan I2S (SCK=%u, WS=%u, SD=%u)\n", _sckPin, _wsPin, _sdPin);
        i2s_driver_uninstall(I2S_PORT);
        _ready = false;
        return false;
    }

    i2s_zero_dma_buffer(I2S_PORT);
    _ready = true;
    Serial.printf("[INMP441] Da khoi tao I2S 16kHz thanh cong (SCK=%u, WS=%u, SD=%u)\n",
                  _sckPin, _wsPin, _sdPin);
    return true;
}

void Inmp441Sensor::sleep() {
    if (!_ready) return;
    i2s_stop(I2S_PORT);
    i2s_driver_uninstall(I2S_PORT);
    _ready = false;
    Serial.println("[INMP441] Da tat driver I2S.");
}

float Inmp441Sensor::goertzelMagnitude(const float* samples, size_t count,
                                       float targetFreqHz, float sampleRateHz) {
    float k = (count * targetFreqHz) / sampleRateHz;
    float omega = (2.0f * static_cast<float>(M_PI) * k) / static_cast<float>(count);
    float coeff = 2.0f * cosf(omega);

    float sPrev = 0.0f;
    float sPrev2 = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        float s = samples[i] + coeff * sPrev - sPrev2;
        sPrev2 = sPrev;
        sPrev = s;
    }

    float power = (sPrev2 * sPrev2) + (sPrev * sPrev) - (coeff * sPrev * sPrev2);
    if (power < 0.0f) power = 0.0f;
    return sqrtf(power) / static_cast<float>(count);
}

bool Inmp441Sensor::readAndProcess(AudioFeatures& outFeatures) {
    if (!_ready) {
        outFeatures.sensorReady = false;
        return false;
    }

    size_t bytesRead = 0;
    esp_err_t err = i2s_read(I2S_PORT, _rawBuf, sizeof(_rawBuf), &bytesRead, pdMS_TO_TICKS(50));
    if (err != ESP_OK || bytesRead < sizeof(_rawBuf)) {
        return false;
    }

    // Chuyen 24-bit nam trong 32-bit sang float chuan hoa [-1.0, 1.0] & chay chuoi loc DSP
    float sumSq = 0.0f;
    int zeroCrossings = 0;
    float prevSample = 0.0f;

    for (size_t i = 0; i < FRAME_SAMPLES; ++i) {
        // INMP441 xuat du lieu 24-bit dich trai trong tu 32-bit
        float x = static_cast<float>(_rawBuf[i] >> 8) / 8388608.0f;

        // Tang 1: Loai bo DC + Loc thong cao ~100 Hz
        float y = _hpf.update(_dcBlocker.update(x));

        // Tang 2: Loc thong thap ~4 kHz (giu dai tan giong noi)
        y = _lpf.update(y);

        _filtBuf[i] = y;
        sumSq += y * y;

        if (i > 0 && ((y >= 0.0f && prevSample < 0.0f) || (y < 0.0f && prevSample >= 0.0f))) {
            zeroCrossings++;
        }
        prevSample = y;
    }

    // Tang 3: Tinh RMS dBFS -> Trung binh truot -> Loc Kalman 1D
    float rms = sqrtf(sumSq / static_cast<float>(FRAME_SAMPLES));
    float rawDb = 20.0f * log10f(rms + 1e-6f);
    rawDb = constrain(rawDb, -65.0f, 0.0f);

    float avgDb = _dbMa.update(rawDb);
    float smoothDb = _dbKalman.update(avgDb);

    // Tang 4: Nguong on nen thich nghi (Adaptive Noise Floor / VAD)
    float noiseFloor = _noiseFloorLpf.value();
    if (noiseFloor == 0.0f || smoothDb < noiseFloor + VAD_MARGIN_DB) {
        noiseFloor = _noiseFloorLpf.update(smoothDb);
    }
    bool voiceActive = (smoothDb > (noiseFloor + VAD_MARGIN_DB)) && (smoothDb > -48.0f);

    // Tang 5: Rut dac trung tan so 4 dai bang Goertzel (nhe hon FFT, chuan cho Edge AI)
    float bLow     = goertzelMagnitude(_filtBuf, FRAME_SAMPLES, 250.0f, SAMPLE_RATE_HZ) * 1000.0f;
    float bMidLow  = goertzelMagnitude(_filtBuf, FRAME_SAMPLES, 700.0f, SAMPLE_RATE_HZ) * 1000.0f;
    float bMidHigh = goertzelMagnitude(_filtBuf, FRAME_SAMPLES, 1600.0f, SAMPLE_RATE_HZ) * 1000.0f;
    float bHigh    = goertzelMagnitude(_filtBuf, FRAME_SAMPLES, 3200.0f, SAMPLE_RATE_HZ) * 1000.0f;

    outFeatures.sensorReady  = true;
    outFeatures.voiceActive  = voiceActive;
    outFeatures.rmsDb        = smoothDb;
    outFeatures.noiseFloorDb = noiseFloor;
    outFeatures.zcr          = static_cast<float>(zeroCrossings) / static_cast<float>(FRAME_SAMPLES);
    outFeatures.bandLow      = bLow;
    outFeatures.bandMidLow   = bMidLow;
    outFeatures.bandMidHigh  = bMidHigh;
    outFeatures.bandHigh     = bHigh;
    return true;
}
