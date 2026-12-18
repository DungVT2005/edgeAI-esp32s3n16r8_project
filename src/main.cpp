#include <Arduino.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"

#include "Config.h"
#include "DhtSensor.h"
#include "LdrSensor.h"
#include "IrSensor.h"
#include "Max30102Sensor.h"
#include "Inmp441Sensor.h"
#include "DisplayManager.h"
#include "ButtonManager.h"
#include "MqttManager.h"
#include "AiModel.h"
#include "HealthAiModel.h"
#include "AudioAiModel.h"

// ============================================================
// Module instances
// ============================================================
DhtSensor dhtSensor(PIN_DHT_DATA);
LdrSensor ldrSensor(PIN_LDR_AO);
IrSensor irSensor(PIN_IR_OUT);
Max30102Sensor max30102Sensor;
Inmp441Sensor inmp441Sensor(PIN_I2S_SCK, PIN_I2S_WS, PIN_I2S_SD);
DisplayManager displayManager;
ButtonManager buttonManager(PIN_BUTTON, DEBOUNCE_DELAY_MS, LONG_PRESS_MS, SLEEP_PRESS_MS, BUTTON_COOLDOWN_MS);
MqttManager mqttManager;
AiModel aiModel;
HealthAiModel healthAiModel;
AudioAiModel audioAiModel;

// ============================================================
// Du lieu chia se giua Core 0 (Network) va Core 1 (DSP/AI/UI)
// ============================================================
struct SensorAiPacket {
    float temperature;
    float humidity;
    int lightLevel;
    bool irDetected;
    RoomState state;
    float confidence;
    uint32_t inferenceUs;
};

struct HealthPacket {
    float bpm;
    float spo2;
    float hrvRmssd;
    float perfusionIndex;
    float peakStability;
    HealthState aiState;
    float aiConf;
};

struct AudioPacket {
    float rmsDb;
    float zcr;
    float bandLow;
    float bandMidLow;
    float bandMidHigh;
    float bandHigh;
    AudioClass aiClass;
    float aiConf;
};

struct SystemState {
    DisplayMode currentMode;
    bool mqttPublishEnabled;
    bool wifiConnected;
    bool mqttConnected;
    SensorAiPacket latestEnv;
    HealthReading latestHealth;
    HealthAiPrediction latestHealthAi;
    AudioFeatures latestAudio;
    AudioAiPrediction latestAudioAi;
    uint32_t totalPredictions;
};

SystemState sysState = {
    DisplayMode::MAIN_MONITOR,
    true,
    false,
    false,
    {0.0f, 0.0f, 4095, false, RoomState::UNKNOWN, 0.0f, 0},
    {false, false, false, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
    {HealthState::UNKNOWN, 0.0f, false},
    {false, false, -60.0f, -55.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {AudioClass::IM_LANG, 1.0f, false},
    0
};

// Dong bo FreeRTOS (Bien dung chung + Mutex cho UI; 3 Queue cho luong MQTT)
SemaphoreHandle_t stateMutex  = nullptr;
SemaphoreHandle_t i2cMutex    = nullptr;
QueueHandle_t     mqttQueue   = nullptr;
QueueHandle_t     healthQueue = nullptr;
QueueHandle_t     audioQueue  = nullptr;

// Task handles de tam dung an toan truoc khi vao Deep Sleep
TaskHandle_t taskNetworkHandle  = nullptr;
TaskHandle_t taskMax30102Handle = nullptr;
TaskHandle_t taskAudioHandle    = nullptr;

// ============================================================
// Den RGB onboard (GPIO 48) bao trang thai Edge AI
// ============================================================
void updateRgbStatusLed(const SystemState& snap) {
    uint8_t r = 0, g = 0, b = 0;

    if (snap.currentMode == DisplayMode::HEALTH_MONITOR &&
        snap.latestHealth.fingerDetected && snap.latestHealth.stabilized) {
        // Khi dang o man hinh 4/5 MAX30102 Health -> doi mau theo Health Edge AI
        switch (snap.latestHealthAi.state) {
            case HealthState::RESTING_NORMAL:    r = 0;  g = 15; b = 30; break; // Xanh duong: Nghi ngoi
            case HealthState::STRESSED_ELEVATED: r = 25; g = 0;  b = 25; break; // Tim: Cang thang
            case HealthState::POST_EXERCISE:     r = 30; g = 12; b = 0;  break; // Cam: Van dong
            case HealthState::MOTION_ARTIFACT:   r = 30; g = 0;  b = 0;  break; // Do: Rung tay
            default:                             r = 10; g = 10; b = 10; break;
        }
    } else {
        // Mac dinh: doi mau theo Room Edge AI
        switch (snap.latestEnv.state) {
            case RoomState::COMFORTABLE:            r = 0;  g = 25; b = 0;  break; // Xanh la: Thoai mai
            case RoomState::SLIGHTLY_UNCOMFORTABLE: r = 25; g = 18; b = 0;  break; // Vang: Hoi kho chiu
            case RoomState::UNCOMFORTABLE:          r = 30; g = 0;  b = 0;  break; // Do: Kho chiu
            default:                                r = 0;  g = 0;  b = 20; break; // Xanh duong: Khoi dong
        }
    }

    neopixelWrite(PIN_RGB_LED, r, g, b);
}

// ============================================================
// Ham cap nhat OLED an toan da luong (co khoa i2cMutex)
// ============================================================
void refreshDisplaySafe() {
    SystemState snap;
    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        snap = sysState;
        xSemaphoreGive(stateMutex);
    } else {
        return;
    }

    updateRgbStatusLed(snap);

    const char* roomLabel   = aiModel.labelToString(snap.latestEnv.state);
    const char* healthLabel = healthAiModel.labelToDisplay(snap.latestHealthAi.state);
    const char* audioLabel  = audioAiModel.labelToDisplay(snap.latestAudioAi.cls);
    bool mqttActive = snap.mqttPublishEnabled && snap.mqttConnected;

    if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        switch (snap.currentMode) {
            case DisplayMode::MAIN_MONITOR:
                displayManager.showMainScreen(
                    snap.latestEnv.temperature,
                    snap.latestEnv.humidity,
                    snap.latestEnv.lightLevel,
                    snap.latestEnv.irDetected,
                    roomLabel,
                    snap.latestEnv.confidence,
                    mqttActive
                );
                break;
            case DisplayMode::AI_DETAILS:
                displayManager.showAiDetailScreen(
                    roomLabel,
                    snap.latestEnv.confidence,
                    snap.latestEnv.inferenceUs,
                    snap.totalPredictions
                );
                break;
            case DisplayMode::SYSTEM_MQTT:
                displayManager.showSystemScreen(
                    snap.wifiConnected,
                    snap.mqttConnected,
                    snap.mqttPublishEnabled,
                    ESP.getFreeHeap() / 1024
                );
                break;
            case DisplayMode::HEALTH_MONITOR:
                displayManager.showHealthScreen(
                    snap.latestHealth.sensorReady,
                    snap.latestHealth.fingerDetected,
                    snap.latestHealth.stabilized,
                    snap.latestHealth.warmupBeats,
                    snap.latestHealth.bpm,
                    snap.latestHealth.spo2,
                    snap.latestHealth.hrvRmssd,
                    snap.latestHealth.perfusionIndex,
                    healthLabel,
                    snap.latestHealthAi.confidence
                );
                break;
            case DisplayMode::AUDIO_MONITOR:
                displayManager.showAudioScreen(
                    snap.latestAudio.sensorReady,
                    snap.latestAudio.rmsDb,
                    snap.latestAudio.noiseFloorDb,
                    snap.latestAudio.voiceActive,
                    audioLabel,
                    snap.latestAudioAi.confidence,
                    snap.latestAudioAi.usingMlModel
                );
                break;
        }
        xSemaphoreGive(i2cMutex);
    }
}

// ============================================================
// CORE 0: TaskNetwork - Chuyen lo Wi-Fi & MQTT (khong chan Core 1)
// ============================================================
void taskNetwork(void* parameter) {
    (void)parameter;
    Serial.printf("[FreeRTOS] TaskNetwork dang chay tren Core %d\n", xPortGetCoreID());

    mqttManager.begin();

    SensorAiPacket envPkt;
    HealthPacket healthPkt;
    AudioPacket audioPkt;

    for (;;) {
        bool publishEnabled = true;
        if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            publishEnabled = sysState.mqttPublishEnabled;
            xSemaphoreGive(stateMutex);
        }

        if (publishEnabled) {
            mqttManager.loop();
        } else if (mqttManager.isConnected()) {
            mqttManager.disconnect();
        }

        bool wifiOk = (WiFi.status() == WL_CONNECTED);
        bool mqttOk = publishEnabled && mqttManager.isConnected();

        if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            sysState.wifiConnected = wifiOk;
            sysState.mqttConnected = mqttOk;
            xSemaphoreGive(stateMutex);
        }

        // 1. Gui du lieu moi truong + Room Edge AI
        while (xQueueReceive(mqttQueue, &envPkt, 0) == pdTRUE) {
            if (publishEnabled && mqttManager.isConnected()) {
                const char* label = aiModel.labelToString(envPkt.state);
                mqttManager.publishSensorData(envPkt.temperature, envPkt.humidity, envPkt.lightLevel, envPkt.irDetected);
                mqttManager.publishPrediction(
                    envPkt.temperature, envPkt.humidity, envPkt.lightLevel, envPkt.irDetected,
                    label, envPkt.confidence, envPkt.inferenceUs
                );
            }
        }

        // 2. Gui du lieu suc khoe MAX30102 + Health Edge AI
        while (xQueueReceive(healthQueue, &healthPkt, 0) == pdTRUE) {
            if (publishEnabled && mqttManager.isConnected()) {
                mqttManager.publishHealthData(
                    healthPkt.bpm, healthPkt.spo2, healthPkt.hrvRmssd,
                    healthPkt.perfusionIndex, healthPkt.peakStability,
                    healthAiModel.labelToSlug(healthPkt.aiState)
                );
            }
        }

        // 3. Gui du lieu am thanh INMP441 + Audio Edge AI
        while (xQueueReceive(audioQueue, &audioPkt, 0) == pdTRUE) {
            if (publishEnabled && mqttManager.isConnected()) {
                mqttManager.publishAudioData(
                    audioPkt.rmsDb, audioPkt.zcr, audioPkt.bandLow, audioPkt.bandMidLow,
                    audioPkt.bandMidHigh, audioPkt.bandHigh,
                    audioAiModel.labelToSlug(audioPkt.aiClass)
                );
            }
        }

        vTaskDelay(pdMS_TO_TICKS(40));
    }
}

// ============================================================
// CORE 1: TaskMax30102 - Doc PPG 100Hz + DSP 5 tang + Health Edge AI
// ============================================================
void taskMax30102(void* parameter) {
    (void)parameter;
    Serial.printf("[FreeRTOS] TaskMax30102 (100Hz DSP + HealthAI) dang chay tren Core %d\n", xPortGetCoreID());

    uint32_t lastPublishMs = 0;

    for (;;) {
        if (max30102Sensor.isReady()) {
            if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
                max30102Sensor.update();
                xSemaphoreGive(i2cMutex);
            }

            HealthReading hr = max30102Sensor.getReading();
            HealthAiPrediction hAi = {HealthState::UNKNOWN, 0.0f, false};

            if (hr.fingerDetected && hr.stabilized && hr.bpm >= 45.0f) {
                hAi = healthAiModel.predict(hr.bpm, hr.spo2, hr.hrvRmssd, hr.perfusionIndex, hr.peakStability);
            }

            if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
                sysState.latestHealth = hr;
                sysState.latestHealthAi = hAi;
                xSemaphoreGive(stateMutex);
            }

            uint32_t now = millis();
            if (hr.fingerDetected && hr.stabilized && hr.bpm >= 45.0f && (now - lastPublishMs >= 1000)) {
                lastPublishMs = now;
                HealthPacket pkt = {
                    hr.bpm, hr.spo2, hr.hrvRmssd, hr.perfusionIndex, hr.peakStability,
                    hAi.state, hAi.confidence
                };
                if (xQueueSend(healthQueue, &pkt, 0) != pdTRUE) {
                    HealthPacket dummy;
                    xQueueReceive(healthQueue, &dummy, 0);
                    xQueueSend(healthQueue, &pkt, 0);
                }
                Serial.printf("[Core %d][MAX30102] BPM=%.1f | SpO2=%.1f%% | HRV=%.1fms | PI=%.2f%% | SD=%.1f => %s\n",
                              xPortGetCoreID(), hr.bpm, hr.spo2, hr.hrvRmssd, hr.perfusionIndex, hr.peakStability,
                              healthAiModel.labelToDisplay(hAi.state));
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ============================================================
// CORE 1: TaskAudio - Doc INMP441 I2S 16kHz + DSP + Audio Edge AI
// ============================================================
void taskAudio(void* parameter) {
    (void)parameter;
    Serial.printf("[FreeRTOS] TaskAudio (16kHz I2S + AudioAI) dang chay tren Core %d\n", xPortGetCoreID());

    uint32_t lastPublishMs = 0;
    uint32_t holdLabelUntilMs = 0;
    uint32_t lastVoiceActionMs = 0;
    AudioAiPrediction heldPred = {AudioClass::IM_LANG, 1.0f, false};

    for (;;) {
        if (inmp441Sensor.isReady()) {
            AudioFeatures feat;
            if (inmp441Sensor.readAndProcess(feat)) {
                AudioAiPrediction pred = audioAiModel.predict(feat);
                uint32_t now = millis();

                // Logic dieu khien thong minh: CHI kich hoat khi da train audio_model.h (usingMlModel == true),
                // do tu tin >= 75% va chong lap 1.5 giay (tranh nhieu phong / chan I2S ho tu nhay mode OLED)
                if (pred.usingMlModel && feat.voiceActive && pred.confidence >= 0.75f &&
                    (now - lastVoiceActionMs >= 1500)) {
                    if (pred.cls == AudioClass::BAT_DEN) {
                        digitalWrite(PIN_VOICE_LED, HIGH);
                        lastVoiceActionMs = now;
                        Serial.printf("[VoiceAction] BAT DEN (%.0f%%) -> LED GPIO %u = ON\n",
                                      pred.confidence * 100.0f, PIN_VOICE_LED);
                    } else if (pred.cls == AudioClass::TAT_DEN) {
                        digitalWrite(PIN_VOICE_LED, LOW);
                        lastVoiceActionMs = now;
                        Serial.printf("[VoiceAction] TAT DEN (%.0f%%) -> LED GPIO %u = OFF\n",
                                      pred.confidence * 100.0f, PIN_VOICE_LED);
                    } else if (pred.cls == AudioClass::DO_TIM) {
                        if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
                            sysState.currentMode = DisplayMode::HEALTH_MONITOR;
                            xSemaphoreGive(stateMutex);
                        }
                        lastVoiceActionMs = now;
                        Serial.printf("[VoiceAction] DO TIM (%.0f%%) -> Nhay OLED sang 4/5 HEALTH\n",
                                      pred.confidence * 100.0f);
                    } else if (pred.cls == AudioClass::VO_TAY && pred.confidence >= 0.80f && feat.rmsDb > -30.0f) {
                        uint8_t nextMode = 0;
                        if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
                            nextMode = (static_cast<uint8_t>(sysState.currentMode) + 1) % 5;
                            sysState.currentMode = static_cast<DisplayMode>(nextMode);
                            xSemaphoreGive(stateMutex);
                        }
                        lastVoiceActionMs = now;
                        Serial.printf("[VoiceAction] VO TAY (%.0f%%, %.1fdB) -> Chuyen OLED sang %u/5\n",
                                      pred.confidence * 100.0f, feat.rmsDb, nextMode + 1);
                    }
                }

                // Giu nhan khau lenh vua noi 1.5 giay tren OLED cho nguoi dung kip doc
                if (feat.voiceActive && pred.cls != AudioClass::IM_LANG) {
                    heldPred = pred;
                    holdLabelUntilMs = now + 1500;
                } else if (now < holdLabelUntilMs) {
                    pred = heldPred;
                    feat.voiceActive = true;
                }

                if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(15)) == pdTRUE) {
                    sysState.latestAudio = feat;
                    sysState.latestAudioAi = pred;
                    xSemaphoreGive(stateMutex);
                }

                // Gui 6 dac trung am thanh len MQTT moi 350ms de thu mau / theo doi
                if (now - lastPublishMs >= 350) {
                    lastPublishMs = now;
                    AudioPacket pkt = {
                        feat.rmsDb, feat.zcr, feat.bandLow, feat.bandMidLow,
                        feat.bandMidHigh, feat.bandHigh, pred.cls, pred.confidence
                    };
                    if (xQueueSend(audioQueue, &pkt, 0) != pdTRUE) {
                        AudioPacket dummy;
                        xQueueReceive(audioQueue, &dummy, 0);
                        xQueueSend(audioQueue, &pkt, 0);
                    }
                }
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(200));
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// ============================================================
// CORE 1: TaskComputeAndUI - Cam bien moi truong, Room AI, OLED & Button
// ============================================================
void runSensorAndAiCycle() {
    DhtReading dht = dhtSensor.read();
    int lightLevel = ldrSensor.readAveraged(10);
    bool irDetected = irSensor.isDetected();

    if (!dht.valid) {
        Serial.println("[DHT22] Loi doc cam bien (NaN)! Kiem tra day DATA o GPIO 5 va nguon 3.3V.");
        return;
    }

    AiPrediction pred = aiModel.predictDetailed(dht.temperature, dht.humidity, lightLevel, irDetected);
    const char* label = aiModel.labelToString(pred.state);

    SensorAiPacket pkt = {
        dht.temperature,
        dht.humidity,
        lightLevel,
        irDetected,
        pred.state,
        pred.confidence,
        pred.inferenceUs
    };

    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        sysState.latestEnv = pkt;
        sysState.totalPredictions++;
        xSemaphoreGive(stateMutex);
    }

    Serial.printf("[Core %d][Sensor] Temp=%.1f C | Hum=%.1f %% | Light=%d | IR=%d\n",
                  xPortGetCoreID(), pkt.temperature, pkt.humidity, pkt.lightLevel, pkt.irDetected ? 1 : 0);
    Serial.printf("[Core %d][RoomAI] Du doan: %s (Tu tin: %.0f%% | %lu us)\n",
                  xPortGetCoreID(), label, pkt.confidence * 100.0f, static_cast<unsigned long>(pkt.inferenceUs));

    if (xQueueSend(mqttQueue, &pkt, 0) != pdTRUE) {
        SensorAiPacket dummy;
        xQueueReceive(mqttQueue, &dummy, 0);
        xQueueSend(mqttQueue, &pkt, 0);
    }

    refreshDisplaySafe();
}

// ============================================================
// Tat toan bo ngoai vi & dua ESP32-S3 vao Deep Sleep (thuc day bang PIN_BUTTON)
// ============================================================
void enterDeepSleep() {
    Serial.println("[System] Giu >= 5s -> Dang tat toan bo he thong & vao Deep Sleep...");

    // 1. Giu khoa i2cMutex TRUOC khi suspend TaskMax30102 de tranh treo bus I2C dang do giao dich
    bool hasI2c = (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(500)) == pdTRUE);

    if (taskNetworkHandle != nullptr)  vTaskSuspend(taskNetworkHandle);
    if (taskMax30102Handle != nullptr) vTaskSuspend(taskMax30102Handle);
    if (taskAudioHandle != nullptr)    vTaskSuspend(taskAudioHandle);

    // 2. Hien thi thong bao & cho nguoi dung nha nut truoc khi ngu
    //    (Neu khong cho nha nut, ext0 muc LOW se danh thuc ESP32 ngay lap tuc)
    displayManager.showSplash("SYSTEM SLEEP", "Tha nut de ngu...");

    uint32_t highSince = 0;
    while (true) {
        if (digitalRead(PIN_BUTTON) == HIGH) {
            if (highSince == 0) highSince = millis();
            if (millis() - highSince >= 100) break;
        } else {
            highSince = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    displayManager.showSplash("SYSTEM SLEEP", "Giu 2s de mo lai");
    vTaskDelay(pdMS_TO_TICKS(500));

    // 3. Tat man hinh OLED, cam bien MAX30102, micro INMP441, LED
    displayManager.sleep();
    max30102Sensor.sleep();
    if (hasI2c) {
        xSemaphoreGive(i2cMutex);
    }

    inmp441Sensor.sleep();
    neopixelWrite(PIN_RGB_LED, 0, 0, 0);
    digitalWrite(PIN_VOICE_LED, LOW);

    // 4. Ngat MQTT va tat Wi-Fi
    mqttManager.disconnect();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);

    // 5. Cau hinh danh thuc bang nut nhan GPIO 7 (RTC GPIO, kich hoat muc LOW)
    gpio_num_t wakePin = static_cast<gpio_num_t>(PIN_BUTTON);
    rtc_gpio_pullup_en(wakePin);
    rtc_gpio_pulldown_dis(wakePin);
    esp_sleep_enable_ext0_wakeup(wakePin, 0);

    Serial.println("[System] Goodnight! Nhan nut GPIO 7 de danh thuc he thong.");
    Serial.flush();
    delay(50);

    esp_deep_sleep_start();
}

void taskComputeAndUI(void* parameter) {
    (void)parameter;
    Serial.printf("[FreeRTOS] TaskComputeAndUI dang chay tren Core %d\n", xPortGetCoreID());

    vTaskDelay(pdMS_TO_TICKS(1500));
    runSensorAndAiCycle();

    uint32_t lastSampleTime = millis();
    uint32_t lastUiRefresh  = millis();

    for (;;) {
        ButtonEvent btn = buttonManager.update();
        if (btn == ButtonEvent::SHORT_PRESS) {
            uint8_t nextMode = 0;
            if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                nextMode = (static_cast<uint8_t>(sysState.currentMode) + 1) % 5;
                sysState.currentMode = static_cast<DisplayMode>(nextMode);
                xSemaphoreGive(stateMutex);
            }
            Serial.printf("[Button] Nhan nhanh (<3s) -> Chuyen man hinh %u/5\n", nextMode + 1);
            refreshDisplaySafe();
        } else if (btn == ButtonEvent::LONG_PRESS_3S) {
            DisplayMode modeNow = DisplayMode::MAIN_MONITOR;
            if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                modeNow = sysState.currentMode;
                if (modeNow == DisplayMode::SYSTEM_MQTT) {
                    sysState.mqttPublishEnabled = !sysState.mqttPublishEnabled;
                    Serial.printf("[Button] Nhan giu 3s (Mode MQTT) -> MQTT: %s\n",
                                  sysState.mqttPublishEnabled ? "ON (Ket noi lai)" : "OFF (Ngat ket noi)");
                }
                xSemaphoreGive(stateMutex);
            }

            if (modeNow == DisplayMode::SYSTEM_MQTT) {
                refreshDisplaySafe();
            } else {
                Serial.println("[Button] Dang giu 3s -> Giu tiep den 5s de tat toan bo he thong...");
            }
        } else if (btn == ButtonEvent::LONG_PRESS_5S) {
            DisplayMode modeNow = DisplayMode::MAIN_MONITOR;
            if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                modeNow = sysState.currentMode;
                xSemaphoreGive(stateMutex);
            }

            if (modeNow != DisplayMode::SYSTEM_MQTT) {
                enterDeepSleep();
            }
        }

        uint32_t now = millis();
        if (now - lastSampleTime >= SAMPLE_INTERVAL_MS) {
            lastSampleTime = now;
            runSensorAndAiCycle();
            lastUiRefresh = now;
        } else if (now - lastUiRefresh >= 250) {
            // Cap nhat OLED moi 250ms de man hinh 4/5 (MAX30102) va 5/5 (INMP441) muot ma
            lastUiRefresh = now;
            refreshDisplaySafe();
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// ============================================================
// Kiem tra giu nut >= 2 giay khi thuc day tu Deep Sleep (tranh cham nham)
// ============================================================
void verifyWakeupHoldOrSleepAgain() {
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0) {
        return;
    }

    gpio_num_t wakePin = static_cast<gpio_num_t>(PIN_BUTTON);
    rtc_gpio_deinit(wakePin);
    pinMode(PIN_BUTTON, INPUT_PULLUP);

    // Cho du WAKE_HOLD_MS (bo qua nhieu tiep diem HIGH ngan < 40ms)
    uint32_t holdStart = millis();
    uint32_t highSince = 0;
    while (millis() - holdStart < WAKE_HOLD_MS) {
        if (digitalRead(PIN_BUTTON) == HIGH) {
            if (highSince == 0) highSince = millis();
            if (millis() - highSince >= 40) {
                // Chua du 2 giay ma da nha nut -> quay lai Deep Sleep ngay
                rtc_gpio_pullup_en(wakePin);
                rtc_gpio_pulldown_dis(wakePin);
                esp_sleep_enable_ext0_wakeup(wakePin, 0);
                esp_deep_sleep_start();
            }
        } else {
            highSince = 0;
        }
        delay(10);
    }
}

// ============================================================
// SETUP & LOOP
// ============================================================
void setup() {
    // Kiem tra ngay dau setup() truoc khi bat OLED/LED/Wi-Fi
    verifyWakeupHoldOrSleepAgain();

    Serial.begin(115200);
    delay(800);
    Serial.println("\n====================================================");
    Serial.println("  SMART ROOM + HEALTH + AUDIO EDGE AI (ESP32-S3)    ");
    Serial.println("====================================================");

    stateMutex  = xSemaphoreCreateMutex();
    i2cMutex    = xSemaphoreCreateMutex();
    mqttQueue   = xQueueCreate(8, sizeof(SensorAiPacket));
    healthQueue = xQueueCreate(8, sizeof(HealthPacket));
    audioQueue  = xQueueCreate(8, sizeof(AudioPacket));

    dhtSensor.begin();
    ldrSensor.begin();
    irSensor.begin();
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BUTTON));
    buttonManager.begin();
    pinMode(PIN_VOICE_LED, OUTPUT);
    digitalWrite(PIN_VOICE_LED, LOW);
    aiModel.begin();
    healthAiModel.begin();
    audioAiModel.begin();

    displayManager.begin(PIN_I2C_SDA, PIN_I2C_SCL, OLED_I2C_ADDR);
    displayManager.showSplash("SMART ROOM AI", "3-Branch EdgeAI");

    // Khoi tao MAX30102 (I2C chung OLED) & INMP441 (I2S rieng)
    max30102Sensor.begin(Wire);
    sysState.latestHealth = max30102Sensor.getReading();

    inmp441Sensor.begin();
    sysState.latestAudio.sensorReady = inmp441Sensor.isReady();

    // Doi chieu nhanh 6 mau Python vs ESP32-S3 cho Room AI
    aiModel.runSelfTest();

    // Core 0: Ket noi Wi-Fi & MQTT
    xTaskCreatePinnedToCore(taskNetwork, "TaskNetwork", 4096, nullptr, 1, &taskNetworkHandle, 0);

    // Core 1: MAX30102 100Hz + HealthAI (uu tien 3)
    xTaskCreatePinnedToCore(taskMax30102, "TaskMax30102", 4096, nullptr, 3, &taskMax30102Handle, 1);

    // Core 1: INMP441 16kHz I2S + AudioAI (uu tien 2)
    xTaskCreatePinnedToCore(taskAudio, "TaskAudio", 4096, nullptr, 2, &taskAudioHandle, 1);

    // Core 1: Cam bien moi truong + RoomAI + Button + OLED (uu tien 2)
    xTaskCreatePinnedToCore(taskComputeAndUI, "TaskComputeUI", 6144, nullptr, 2, nullptr, 1);
}

void loop() {
    vTaskDelete(nullptr);
}
