#ifndef AUDIO_AI_MODEL_H
#define AUDIO_AI_MODEL_H

#include <Arduino.h>
#include "Inmp441Sensor.h"

enum class AudioClass : int {
    IM_LANG = 0,     // Yen tinh
    BAT_DEN = 1,     // Khau lenh "Bat den" (hoac Noi chuyen o che do chua train)
    TAT_DEN = 2,     // Khau lenh "Tat den"
    DO_TIM  = 3,     // Khau lenh "Do tim"
    VO_TAY  = 4,     // Vo tay / go cua
    UNKNOWN = -1
};

struct AudioAiPrediction {
    AudioClass cls;
    float confidence;
    bool usingMlModel; // true neu dang chay mo hinh emlearn da train (audio_model.h)
};

class AudioAiModel {
public:
    AudioAiModel();
    void begin();
    AudioAiPrediction predict(const AudioFeatures& feat);
    const char* labelToDisplay(AudioClass cls);
    const char* labelToSlug(AudioClass cls);
};

#endif // AUDIO_AI_MODEL_H
