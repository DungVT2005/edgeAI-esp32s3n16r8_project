#ifndef AI_MODEL_H
#define AI_MODEL_H

#include <Arduino.h>

enum class RoomState : int {
    COMFORTABLE = 0,
    SLIGHTLY_UNCOMFORTABLE = 1,
    UNCOMFORTABLE = 2,
    UNKNOWN = -1
};

struct AiPrediction {
    RoomState state;
    float confidence;        // Do tu tin (0.0 -> 1.0)
    uint32_t inferenceUs;    // Thoi gian suy luan (microseconds)
};

class AiModel {
public:
    AiModel();
    void begin();
    RoomState predict(float temp, float hum, int lightLevel, bool irDetected);
    AiPrediction predictDetailed(float temp, float hum, int lightLevel, bool irDetected);
    const char* labelToString(RoomState state);
    void runSelfTest();
};

#endif // AI_MODEL_H
