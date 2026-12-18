#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

enum class DisplayMode : uint8_t {
    MAIN_MONITOR = 0,
    AI_DETAILS = 1,
    SYSTEM_MQTT = 2,
    HEALTH_MONITOR = 3,
    AUDIO_MONITOR = 4
};

class DisplayManager {
public:
    DisplayManager();
    bool begin(uint8_t sdaPin, uint8_t sclPin, uint8_t i2cAddr = 0x3C);
    bool isReady() const;

    void showSplash(const char* title, const char* subtitle);
    void showMainScreen(float temp, float hum, int lightLevel, bool irDetected,
                        const char* prediction, float confidence, bool mqttConnected);
    void showAiDetailScreen(const char* prediction, float confidence,
                            uint32_t inferenceUs, uint32_t totalPredictions);
    void showSystemScreen(bool wifiConnected, bool mqttConnected,
                          bool mqttEnabled, uint32_t freeHeapKb);
    void showHealthScreen(bool sensorReady, bool fingerDetected, bool stabilized,
                          uint8_t warmupBeats, float bpm, float spo2,
                          float hrvRmssd, float pi, const char* healthAiLabel, float healthConf);
    void showAudioScreen(bool sensorReady, float rmsDb, float noiseFloorDb,
                         bool voiceActive, const char* audioAiLabel, float audioConf, bool usingMl);
    void sleep();

private:
    Adafruit_SSD1306 _oled;
    bool _initialized;
};

#endif // DISPLAY_MANAGER_H
