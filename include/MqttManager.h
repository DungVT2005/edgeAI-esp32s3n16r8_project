#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

class MqttManager {
public:
    MqttManager();
    void begin();
    void loop();
    void disconnect();
    bool isConnected();
    bool publishSensorData(float temp, float hum, int lightLevel, bool irDetected);
    bool publishPrediction(float temp, float hum, int lightLevel, bool irDetected,
                           const char* label, float confidence, uint32_t inferenceUs);
    bool publishHealthData(float bpm, float spo2, float hrvRmssd,
                           float perfusionIndex, float peakStability, const char* healthLabel);
    bool publishAudioData(float rmsDb, float zcr, float bandLow, float bandMidLow,
                          float bandMidHigh, float bandHigh, const char* audioLabel);

private:
    void connectWiFi();
    void connectMqtt();

    WiFiClient _wifiClient;
    PubSubClient _mqttClient;
    uint32_t _lastReconnectAttempt;
};

#endif // MQTT_MANAGER_H
