#ifndef HEALTH_AI_MODEL_H
#define HEALTH_AI_MODEL_H

#include <Arduino.h>

enum class HealthState : int {
    RESTING_NORMAL = 0,
    STRESSED_ELEVATED = 1,
    POST_EXERCISE = 2,
    MOTION_ARTIFACT = 3,
    UNKNOWN = -1
};

struct HealthAiPrediction {
    HealthState state;
    float confidence;
    bool usingMlModel; // true neu dang chay mo hinh emlearn da train (health_model.h)
};

class HealthAiModel {
public:
    HealthAiModel();
    void begin();
    HealthAiPrediction predict(float bpm, float spo2, float hrvRmssd,
                               float perfusionIndex, float peakStability);
    const char* labelToDisplay(HealthState state);
    const char* labelToSlug(HealthState state);
};

#endif // HEALTH_AI_MODEL_H
