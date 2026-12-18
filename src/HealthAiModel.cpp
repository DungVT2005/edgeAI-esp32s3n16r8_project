#include "HealthAiModel.h"

#if __has_include("health_model.h")
#include "health_model.h"
#define HAS_TRAINED_HEALTH_MODEL 1
#else
#define HAS_TRAINED_HEALTH_MODEL 0
#endif

HealthAiModel::HealthAiModel() {}

void HealthAiModel::begin() {
#if HAS_TRAINED_HEALTH_MODEL
    Serial.println("[HealthAI] Da nap mo hinh Edge AI suc khoe (health_model.h)!");
#else
    Serial.println("[HealthAI] Chua co health_model.h -> Dang dung che do phan loai DSP tam thoi.");
    Serial.println("           (Chay train_health_model.py sau khi thu du du lieu de bat Edge AI)");
#endif
}

HealthAiPrediction HealthAiModel::predict(float bpm, float spo2, float hrvRmssd,
                                          float perfusionIndex, float peakStability) {
#if HAS_TRAINED_HEALTH_MODEL
    // Thu tu feature PHAI khop 100% voi train_health_model.py
    const float features[5] = {bpm, spo2, hrvRmssd, perfusionIndex, peakStability};
    float probs[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    int32_t cls = health_model_predict(features, 5);
    health_model_predict_proba(features, 5, probs, 4);

    if (cls >= 0 && cls <= 3) {
        return HealthAiPrediction{static_cast<HealthState>(cls), probs[cls], true};
    }
    return HealthAiPrediction{HealthState::UNKNOWN, 0.0f, true};
#else
    (void)spo2;
    (void)perfusionIndex;
    // Che do du phong truoc khi nguoi dung train mo hinh health_model.h
    if (peakStability > 120.0f) {
        return HealthAiPrediction{HealthState::MOTION_ARTIFACT, 0.90f, false};
    }
    if (bpm >= 105.0f) {
        return HealthAiPrediction{HealthState::POST_EXERCISE, 0.85f, false};
    }
    if (bpm >= 90.0f && hrvRmssd < 30.0f) {
        return HealthAiPrediction{HealthState::STRESSED_ELEVATED, 0.80f, false};
    }
    return HealthAiPrediction{HealthState::RESTING_NORMAL, 0.85f, false};
#endif
}

const char* HealthAiModel::labelToDisplay(HealthState state) {
    switch (state) {
        case HealthState::RESTING_NORMAL:    return "NGHI NGOI";
        case HealthState::STRESSED_ELEVATED: return "CANG THANG";
        case HealthState::POST_EXERCISE:     return "VAN DONG";
        case HealthState::MOTION_ARTIFACT:   return "RUNG TAY!";
        default:                             return "DANG DO";
    }
}

const char* HealthAiModel::labelToSlug(HealthState state) {
    switch (state) {
        case HealthState::RESTING_NORMAL:    return "resting_normal";
        case HealthState::STRESSED_ELEVATED: return "stressed_elevated";
        case HealthState::POST_EXERCISE:     return "post_exercise";
        case HealthState::MOTION_ARTIFACT:   return "motion_artifact";
        default:                             return "unknown";
    }
}
