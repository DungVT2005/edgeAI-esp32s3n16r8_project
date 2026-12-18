#include "MqttManager.h"
#include "Config.h"
#include <ArduinoJson.h>

MqttManager::MqttManager()
    : _mqttClient(_wifiClient), _lastReconnectAttempt(0) {}

void MqttManager::begin() {
    _mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    connectWiFi();
    if (WiFi.status() == WL_CONNECTED) {
        connectMqtt();
    }
}

void MqttManager::connectWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    Serial.printf("[WiFi] Dang ket noi toi '%s'", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t startAttempt = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 6000) {
        delay(300);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("[WiFi] Da ket noi! IP cua ESP32-S3: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("[WiFi] Ket noi that bai! Kiem tra lai WIFI_SSID / WIFI_PASSWORD trong Config.h");
    }
}

void MqttManager::connectMqtt() {
    if (_mqttClient.connected()) {
        return;
    }

    Serial.printf("[MQTT] Dang ket noi Broker %s:%u ... ", MQTT_BROKER, MQTT_PORT);
    if (_mqttClient.connect(MQTT_CLIENT_ID)) {
        Serial.println("Thanh cong!");
    } else {
        Serial.printf("That bai (ma loi rc=%d). Kiem tra IP may tinh, Mosquitto va Firewall!\n",
                      _mqttClient.state());
    }
}

void MqttManager::loop() {
    if (WiFi.status() != WL_CONNECTED) {
        uint32_t now = millis();
        if (now - _lastReconnectAttempt >= 5000) {
            _lastReconnectAttempt = now;
            connectWiFi();
        }
        return;
    }

    if (!_mqttClient.connected()) {
        uint32_t now = millis();
        if (now - _lastReconnectAttempt >= 5000) {
            _lastReconnectAttempt = now;
            connectMqtt();
        }
    } else {
        _mqttClient.loop();
    }
}

void MqttManager::disconnect() {
    if (_mqttClient.connected()) {
        _mqttClient.disconnect();
        Serial.println("[MQTT] Da ngat ket noi Broker.");
    }
}

bool MqttManager::isConnected() {
    return _mqttClient.connected();
}

bool MqttManager::publishSensorData(float temp, float hum, int lightLevel, bool irDetected) {
    if (!_mqttClient.connected()) {
        Serial.println("[MQTT] Chua ket noi Broker -> Bo qua gui du lieu.");
        return false;
    }

    JsonDocument doc;
    doc["temperature"] = roundf(temp * 10.0f) / 10.0f;
    doc["humidity"]    = roundf(hum * 10.0f) / 10.0f;
    doc["light_level"] = lightLevel;
    doc["ir_detected"] = irDetected ? 1 : 0;

    char payload[160];
    serializeJson(doc, payload, sizeof(payload));

    bool ok = _mqttClient.publish(TOPIC_SENSOR_DATA, payload);
    if (ok) {
        Serial.printf("[MQTT] Da gui len '%s': %s\n", TOPIC_SENSOR_DATA, payload);
    } else {
        Serial.println("[MQTT] Gui du lieu that bai!");
    }
    return ok;
}

bool MqttManager::publishPrediction(float temp, float hum, int lightLevel, bool irDetected,
                                    const char* label, float confidence, uint32_t inferenceUs) {
    if (!_mqttClient.connected()) {
        return false;
    }

    JsonDocument doc;
    doc["temperature"]  = roundf(temp * 10.0f) / 10.0f;
    doc["humidity"]     = roundf(hum * 10.0f) / 10.0f;
    doc["light_level"]  = lightLevel;
    doc["ir_detected"]  = irDetected ? 1 : 0;
    doc["label"]        = label;
    doc["confidence"]   = roundf(confidence * 1000.0f) / 10.0f; // % (0.0 -> 100.0)
    doc["inference_us"] = inferenceUs;

    char payload[256];
    serializeJson(doc, payload, sizeof(payload));
    return _mqttClient.publish(TOPIC_AI_RESULT, payload);
}

bool MqttManager::publishHealthData(float bpm, float spo2, float hrvRmssd,
                                    float perfusionIndex, float peakStability, const char* healthLabel) {
    if (!_mqttClient.connected()) {
        return false;
    }

    JsonDocument doc;
    doc["bpm"]             = roundf(bpm * 10.0f) / 10.0f;
    doc["spo2"]            = roundf(spo2 * 10.0f) / 10.0f;
    doc["hrv_rmssd"]       = roundf(hrvRmssd * 10.0f) / 10.0f;
    doc["perfusion_index"] = roundf(perfusionIndex * 100.0f) / 100.0f;
    doc["peak_stability"]  = roundf(peakStability * 10.0f) / 10.0f;
    doc["label"]           = healthLabel;

    char payload[256];
    serializeJson(doc, payload, sizeof(payload));
    return _mqttClient.publish(TOPIC_HEALTH_DATA, payload);
}

bool MqttManager::publishAudioData(float rmsDb, float zcr, float bandLow, float bandMidLow,
                                   float bandMidHigh, float bandHigh, const char* audioLabel) {
    if (!_mqttClient.connected()) {
        return false;
    }

    JsonDocument doc;
    doc["rms_db"]        = roundf(rmsDb * 10.0f) / 10.0f;
    doc["zcr"]           = roundf(zcr * 1000.0f) / 1000.0f;
    doc["band_low"]      = roundf(bandLow * 100.0f) / 100.0f;
    doc["band_mid_low"]  = roundf(bandMidLow * 100.0f) / 100.0f;
    doc["band_mid_high"] = roundf(bandMidHigh * 100.0f) / 100.0f;
    doc["band_high"]     = roundf(bandHigh * 100.0f) / 100.0f;
    doc["label"]         = audioLabel;

    char payload[256];
    serializeJson(doc, payload, sizeof(payload));
    return _mqttClient.publish(TOPIC_AUDIO_DATA, payload);
}
