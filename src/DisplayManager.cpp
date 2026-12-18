#include "DisplayManager.h"
#include <Wire.h>

static constexpr uint8_t OLED_WIDTH = 128;
static constexpr uint8_t OLED_HEIGHT = 64;

DisplayManager::DisplayManager()
    : _oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1), _initialized(false) {}

bool DisplayManager::begin(uint8_t sdaPin, uint8_t sclPin, uint8_t i2cAddr) {
    Wire.begin(sdaPin, sclPin);

    if (!_oled.begin(SSD1306_SWITCHCAPVCC, i2cAddr)) {
        Serial.printf("[OLED] Khong tim thay man hinh tai dia chi 0x%02X (SDA=GPIO%u, SCL=GPIO%u)!\n",
                      i2cAddr, sdaPin, sclPin);
        Serial.println("[OLED] Kiem tra day VCC(3V3), GND, SDA(8), SCL(9). He thong van chay qua Serial.");
        _initialized = false;
        return false;
    }

    _initialized = true;
    _oled.clearDisplay();
    _oled.setTextColor(SSD1306_WHITE);
    _oled.display();
    Serial.printf("[OLED] Da khoi tao SSD1306 128x64 thanh cong (0x%02X)\n", i2cAddr);
    return true;
}

bool DisplayManager::isReady() const {
    return _initialized;
}

void DisplayManager::showSplash(const char* title, const char* subtitle) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);

    _oled.setTextSize(1);
    _oled.setCursor(14, 18);
    _oled.println(title);

    _oled.drawFastHLine(10, 32, OLED_WIDTH - 20, SSD1306_WHITE);

    _oled.setCursor(16, 40);
    _oled.println(subtitle);
    _oled.display();
}

static const char* shortLabel(const char* prediction) {
    if (strcmp(prediction, "comfortable") == 0) return "COMFORTABLE";
    if (strcmp(prediction, "slightly_uncomfortable") == 0) return "SLIGHTLY UNCOMF";
    if (strcmp(prediction, "uncomfortable") == 0) return "UNCOMFORTABLE";
    return "UNKNOWN";
}

void DisplayManager::showMainScreen(float temp, float hum, int lightLevel, bool irDetected,
                                    const char* prediction, float confidence, bool mqttConnected) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.setTextSize(1);

    // Thanh tieu de (0..10px)
    _oled.setCursor(0, 0);
    _oled.print("SMART ROOM AI");
    _oled.setCursor(92, 0);
    _oled.print(mqttConnected ? "[MQTT]" : "[EDGE]");
    _oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    // Nhiet do & Do am (14..29px)
    _oled.setCursor(0, 14);
    _oled.printf("Temp: %4.1f C", temp);
    _oled.setCursor(0, 24);
    _oled.printf("Hum : %4.1f %%", hum);

    // Anh sang & IR (35..44px)
    const char* lightText = (lightLevel < 2000) ? "SANG" : "TOI";
    _oled.setCursor(0, 35);
    _oled.printf("Light:%-4s  IR:%s", lightText, irDetected ? "CO" : "KO");

    // Khung ket qua Edge AI (46..63px)
    _oled.fillRect(0, 46, OLED_WIDTH, 18, SSD1306_WHITE);
    _oled.setTextColor(SSD1306_BLACK);
    _oled.setCursor(4, 51);
    _oled.printf("%s %.0f%%", shortLabel(prediction), confidence * 100.0f);
    _oled.setTextColor(SSD1306_WHITE);

    _oled.display();
}

void DisplayManager::showAiDetailScreen(const char* prediction, float confidence,
                                        uint32_t inferenceUs, uint32_t totalPredictions) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.setTextSize(1);

    _oled.setCursor(0, 0);
    _oled.print("EDGE AI DETAILS (2/5)");
    _oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    _oled.setCursor(0, 15);
    _oled.println("State:");
    _oled.setCursor(6, 25);
    _oled.println(shortLabel(prediction));

    _oled.setCursor(0, 38);
    _oled.printf("Conf : %.0f%%", confidence * 100.0f);

    _oled.setCursor(0, 48);
    _oled.printf("Time : %lu us", static_cast<unsigned long>(inferenceUs));

    _oled.setCursor(0, 56);
    _oled.printf("Count: %lu", static_cast<unsigned long>(totalPredictions));

    _oled.display();
}

void DisplayManager::showSystemScreen(bool wifiConnected, bool mqttConnected,
                                      bool mqttEnabled, uint32_t freeHeapKb) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.setTextSize(1);

    _oled.setCursor(0, 0);
    _oled.print("SYSTEM & MQTT (3/5)");
    _oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    _oled.setCursor(0, 16);
    _oled.printf("WiFi : %s", wifiConnected ? "Connected" : "Offline");

    _oled.setCursor(0, 26);
    _oled.printf("MQTT : %s", mqttConnected ? "Connected" : "Offline");

    _oled.setCursor(0, 36);
    _oled.printf("Send : %s", mqttEnabled ? "ON (Giu 3s=OFF)" : "OFF(Giu 3s=ON)");

    _oled.setCursor(0, 48);
    _oled.printf("Free RAM: %lu KB", static_cast<unsigned long>(freeHeapKb));

    _oled.setCursor(0, 56);
    _oled.print("Nhan: Doi man hinh");

    _oled.display();
}

void DisplayManager::showHealthScreen(bool sensorReady, bool fingerDetected, bool stabilized,
                                      uint8_t warmupBeats, float bpm, float spo2,
                                      float hrvRmssd, float pi, const char* healthAiLabel, float healthConf) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.setTextSize(1);
    _oled.setCursor(0, 0);
    _oled.print("MAX30102 HEALTH (4/5)");
    _oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    if (!sensorReady) {
        _oled.setCursor(0, 24);
        _oled.println("Chua ket noi MAX30102");
        _oled.setCursor(0, 38);
        _oled.println("SDA:GPIO8  SCL:GPIO9");
        _oled.display();
        return;
    }

    if (!fingerDetected) {
        _oled.setCursor(10, 24);
        _oled.println("Dat ngon tay len");
        _oled.setCursor(16, 36);
        _oled.println("cam bien MAX30102");
        _oled.setCursor(14, 52);
        _oled.println("(Giu yen de do...)");
        _oled.display();
        return;
    }

    // Bo qua cac tin hieu dau tien trong luc bo loc DC/AC + Kalman dang on dinh
    if (!stabilized) {
        _oled.setCursor(8, 22);
        _oled.println("Dang on dinh bo loc");
        _oled.setCursor(22, 35);
        _oled.printf("Nhip: %u / 4 ...", warmupBeats);
        _oled.setCursor(14, 52);
        _oled.println("(Giu yen ngon tay)");
        _oled.display();
        return;
    }

    _oled.setCursor(0, 14);
    _oled.printf("BPM : %5.1f", bpm);
    _oled.setCursor(0, 25);
    _oled.printf("SpO2: %5.1f %%", spo2);
    _oled.setCursor(0, 36);
    _oled.printf("HRV : %4.0fms  PI:%.2f%%", hrvRmssd, pi);

    // Khung ket qua Health Edge AI
    _oled.fillRect(0, 48, OLED_WIDTH, 16, SSD1306_WHITE);
    _oled.setTextColor(SSD1306_BLACK);
    _oled.setCursor(4, 52);
    _oled.printf("AI: %s %.0f%%", healthAiLabel, healthConf * 100.0f);
    _oled.setTextColor(SSD1306_WHITE);

    _oled.display();
}

void DisplayManager::showAudioScreen(bool sensorReady, float rmsDb, float noiseFloorDb,
                                     bool voiceActive, const char* audioAiLabel,
                                     float audioConf, bool usingMl) {
    if (!_initialized) return;

    _oled.clearDisplay();
    _oled.setTextSize(1);
    _oled.setCursor(0, 0);
    _oled.print("INMP441 AUDIO (5/5)");
    _oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    if (!sensorReady) {
        _oled.setCursor(0, 22);
        _oled.println("Chua ket noi INMP441");
        _oled.setCursor(0, 36);
        _oled.println("SCK:11 WS:12 SD:13");
        _oled.display();
        return;
    }

    _oled.setCursor(0, 14);
    _oled.printf("Muc am: %5.1f dB", rmsDb);
    _oled.setCursor(0, 24);
    _oled.printf("Nen on: %5.1f dB %s", noiseFloorDb, usingMl ? "[ML]" : "[DSP]");

    // Thanh bieu dien am luong (-60dB .. -5dB)
    float norm = constrain((rmsDb + 60.0f) / 55.0f, 0.0f, 1.0f);
    int barW = static_cast<int>(norm * (OLED_WIDTH - 4));
    _oled.drawRect(0, 35, OLED_WIDTH, 8, SSD1306_WHITE);
    if (barW > 0) {
        _oled.fillRect(2, 37, barW, 4, SSD1306_WHITE);
    }

    // Khung hien thi ket qua nhan dien am thanh / khau lenh
    _oled.fillRect(0, 47, OLED_WIDTH, 17, SSD1306_WHITE);
    _oled.setTextColor(SSD1306_BLACK);
    _oled.setCursor(4, 52);
    if (voiceActive) {
        _oled.printf("NOI: %s %.0f%%", audioAiLabel, audioConf * 100.0f);
    } else {
        _oled.printf("TT: %s", audioAiLabel);
    }
    _oled.setTextColor(SSD1306_WHITE);

    _oled.display();
}

void DisplayManager::sleep() {
    if (!_initialized) return;
    _oled.clearDisplay();
    _oled.display();
    _oled.ssd1306_command(SSD1306_DISPLAYOFF);
}
