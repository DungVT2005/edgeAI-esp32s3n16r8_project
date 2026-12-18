#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================
// ESP32-S3 N16R8 Pin Configuration
// Luu y: Khong dung GPIO 26-37 (Flash / Octal PSRAM R8),
// GPIO 0, 3, 45, 46 (Strapping), GPIO 19-20 (Native USB),
// GPIO 43-44 (UART0), GPIO 48 (RGB LED onboard).
// ============================================================

// Cam bien chinh
static const uint8_t PIN_LDR_AO   = 4; // ADC1_CH3 (hoat dong on dinh cung Wi-Fi)
static const uint8_t PIN_DHT_DATA = 5; // Digital (DHT22)
static const uint8_t PIN_IR_OUT   = 6; // Digital Input (Dam bao tin hieu <= 3.3V)
static const uint8_t PIN_BUTTON   = 7; // INPUT_PULLUP (noi chan con lai voi GND)

// Bus I2C mac dinh cho ESP32-S3 (OLED SSD1306 / LCD 1602 I2C - dung o Giai doan 5)
static const uint8_t PIN_I2C_SDA = 8;
static const uint8_t PIN_I2C_SCL = 9;

// Dia chi I2C
static const uint8_t OLED_I2C_ADDR     = 0x3C;
static const uint8_t LCD_I2C_ADDR      = 0x27;
static const uint8_t MAX30102_I2C_ADDR = 0x57;
static const uint8_t PIN_MAX30102_INT  = 10; // Tuy chon (khong bat buoc noi)

// Bus I2S cho micro INMP441 (Giai doan 7B - kenh trai L/R noi GND)
static const uint8_t PIN_I2S_SCK = 11; // BCLK
static const uint8_t PIN_I2S_WS  = 12; // LRCLK
static const uint8_t PIN_I2S_SD  = 13; // DOUT

// Den RGB WS2812 onboard tren board ESP32-S3 DevKitC-1 (bao trang thai Edge AI)
static const uint8_t PIN_RGB_LED   = 48;

// Den LED ngoai dieu khien bang giong noi ("BAT DEN" / "TAT DEN") - noi qua tro 220-330 Ohm
static const uint8_t PIN_VOICE_LED = 14;

// ============================================================
// Wi-Fi & MQTT Configuration (Sua trong include/Secrets.h)
// ============================================================
#if __has_include("Secrets.h")
#include "Secrets.h"
#else
#include "Secrets.example.h"
#endif

static const uint16_t MQTT_PORT     = 1883;
static const char*    MQTT_CLIENT_ID = "esp32s3_smart_room";

static const char* TOPIC_SENSOR_DATA = "smartroom/sensors";
static const char* TOPIC_AI_RESULT   = "smartroom/prediction";
static const char* TOPIC_HEALTH_DATA = "smartroom/health";
static const char* TOPIC_AUDIO_DATA  = "smartroom/audio";

// ============================================================
// Timing Configuration
// Luc test Giai doan 1 de 5000 ms (5 giay/lan) cho de quan sat.
// Khi bat dau thu thap du lieu dai ngay (5-7 ngay), doi thanh 60000 (1 phut/lan).
// ============================================================
static const uint32_t SAMPLE_INTERVAL_MS = 5000;
static const uint32_t DEBOUNCE_DELAY_MS  = 60;
static const uint32_t BUTTON_COOLDOWN_MS = 250;  // Khoa nut sau khi nha de tranh nhay nhieu mode
static const uint32_t LONG_PRESS_MS      = 3000; // Nhan giu >= 3 giay (ngat/bat MQTT o mode MQTT)
static const uint32_t SLEEP_PRESS_MS     = 5000; // Nhan giu >= 5 giay (tat toan bo he thong & Deep Sleep)
static const uint32_t WAKE_HOLD_MS       = 2000; // Giu nut >= 2 giay de bat lai he thong tu Deep Sleep

#endif // CONFIG_H
