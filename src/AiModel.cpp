#include "AiModel.h"
#include "room_model.h"

AiModel::AiModel() {}

void AiModel::begin() {
    // Mo hinh Random Forest dang inline C khong can cap phat RAM dong
}

RoomState AiModel::predict(float temp, float hum, int lightLevel, bool irDetected) {
    return predictDetailed(temp, hum, lightLevel, irDetected).state;
}

AiPrediction AiModel::predictDetailed(float temp, float hum, int lightLevel, bool irDetected) {
    // Thu tu feature PHAI khop 100% voi Python: [temperature, humidity, light_level, ir_detected]
    const float features[4] = {
        temp,
        hum,
        static_cast<float>(lightLevel),
        irDetected ? 1.0f : 0.0f
    };

    float probs[3] = {0.0f, 0.0f, 0.0f};
    uint32_t t0 = micros();
    int32_t predictedClass = room_model_predict(features, 4);
    room_model_predict_proba(features, 4, probs, 3);
    uint32_t elapsedUs = micros() - t0;

    RoomState state = RoomState::UNKNOWN;
    float confidence = 0.0f;
    if (predictedClass >= 0 && predictedClass <= 2) {
        state = static_cast<RoomState>(predictedClass);
        confidence = probs[predictedClass];
    }

    return AiPrediction{state, confidence, elapsedUs};
}

const char* AiModel::labelToString(RoomState state) {
    switch (state) {
        case RoomState::COMFORTABLE:
            return "comfortable";
        case RoomState::SLIGHTLY_UNCOMFORTABLE:
            return "slightly_uncomfortable";
        case RoomState::UNCOMFORTABLE:
            return "uncomfortable";
        default:
            return "unknown";
    }
}

void AiModel::runSelfTest() {
    // 6 mau doi chieu lay truc tiep tu ket qua Python export_model.py
    struct TestCase {
        float temp;
        float hum;
        int light;
        bool ir;
        RoomState expected;
    };

    const TestCase cases[] = {
        {24.9f, 67.0f, 4095, false, RoomState::COMFORTABLE},
        {25.2f, 68.7f, 4095, false, RoomState::COMFORTABLE},
        {22.9f, 73.2f, 4095, false, RoomState::SLIGHTLY_UNCOMFORTABLE},
        {17.4f, 71.4f, 4095, false, RoomState::SLIGHTLY_UNCOMFORTABLE},
        {25.3f, 95.5f, 4095, false, RoomState::UNCOMFORTABLE},
        {30.8f, 66.6f, 4095, false, RoomState::UNCOMFORTABLE},
    };

    Serial.println("\n[AI Self-Test] Doi chieu ket qua ESP32-S3 vs Python:");
    int passed = 0;
    const int total = sizeof(cases) / sizeof(cases[0]);

    for (int i = 0; i < total; ++i) {
        AiPrediction res = predictDetailed(cases[i].temp, cases[i].hum, cases[i].light, cases[i].ir);
        bool ok = (res.state == cases[i].expected);
        if (ok) {
            passed++;
        }
        Serial.printf("  Mau %d (T=%.1f, H=%.1f): ESP32=%s (%.0f%%, %lu us) | Python=%s => %s\n",
                      i + 1,
                      cases[i].temp,
                      cases[i].hum,
                      labelToString(res.state),
                      res.confidence * 100.0f,
                      static_cast<unsigned long>(res.inferenceUs),
                      labelToString(cases[i].expected),
                      ok ? "KHOP" : "LECH");
    }

    Serial.printf("[AI Self-Test] Ket qua: %d/%d mau khop voi Python!\n\n", passed, total);
}
