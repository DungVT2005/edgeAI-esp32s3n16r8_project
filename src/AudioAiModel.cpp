#include "AudioAiModel.h"

#if __has_include("audio_model.h")
#include "audio_model.h"
#define HAS_TRAINED_AUDIO_MODEL 1
#else
#define HAS_TRAINED_AUDIO_MODEL 0
#endif

AudioAiModel::AudioAiModel() {}

void AudioAiModel::begin() {
#if HAS_TRAINED_AUDIO_MODEL
    Serial.println("[AudioAI] Da nap mo hinh Edge AI am thanh (audio_model.h)!");
#else
    Serial.println("[AudioAI] Chua co audio_model.h -> Dang dung che do phan loai DSP tam thoi.");
    Serial.println("          (Thu am bang audio_collector.py & chay train_audio_model.py de bat Edge AI)");
#endif
}

AudioAiPrediction AudioAiModel::predict(const AudioFeatures& feat) {
    if (!feat.voiceActive) {
        return AudioAiPrediction{AudioClass::IM_LANG, 1.0f, HAS_TRAINED_AUDIO_MODEL == 1};
    }

#if HAS_TRAINED_AUDIO_MODEL
    // Thu tu 6 feature PHAI khop 100% voi train_audio_model.py
    const float features[6] = {
        feat.rmsDb,
        feat.zcr,
        feat.bandLow,
        feat.bandMidLow,
        feat.bandMidHigh,
        feat.bandHigh
    };
    float probs[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    int32_t cls = audio_model_predict(features, 6);
    audio_model_predict_proba(features, 6, probs, 5);

    if (cls >= 0 && cls <= 4) {
        return AudioAiPrediction{static_cast<AudioClass>(cls), probs[cls], true};
    }
    return AudioAiPrediction{AudioClass::UNKNOWN, 0.0f, true};
#else
    // Che do phan loai DSP tam thoi truoc khi nguoi dung train audio_model.h:
    // Vo tay co ZCR cao & nang luong dai cao lon; giong noi tap trung dai trung
    if (feat.zcr > 0.22f || feat.bandHigh > (feat.bandMidLow * 1.4f)) {
        return AudioAiPrediction{AudioClass::VO_TAY, 0.85f, false};
    }
    return AudioAiPrediction{AudioClass::BAT_DEN, 0.75f, false};
#endif
}

const char* AudioAiModel::labelToDisplay(AudioClass cls) {
#if HAS_TRAINED_AUDIO_MODEL
    switch (cls) {
        case AudioClass::IM_LANG: return "IM LANG";
        case AudioClass::BAT_DEN: return "BAT DEN";
        case AudioClass::TAT_DEN: return "TAT DEN";
        case AudioClass::DO_TIM:  return "DO TIM";
        case AudioClass::VO_TAY:  return "VO TAY!";
        default:                  return "...";
    }
#else
    switch (cls) {
        case AudioClass::IM_LANG: return "IM LANG";
        case AudioClass::VO_TAY:  return "VO TAY / ON";
        default:                  return "CO GIONG NOI";
    }
#endif
}

const char* AudioAiModel::labelToSlug(AudioClass cls) {
    switch (cls) {
        case AudioClass::IM_LANG: return "im_lang";
        case AudioClass::BAT_DEN: return "bat_den";
        case AudioClass::TAT_DEN: return "tat_den";
        case AudioClass::DO_TIM:  return "do_tim";
        case AudioClass::VO_TAY:  return "vo_tay";
        default:                  return "unknown";
    }
}
