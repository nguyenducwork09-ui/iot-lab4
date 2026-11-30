#ifndef ___MAIN_SERVER__
#define ___MAIN_SERVER__
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "global.h"

#define LED1_PIN 48
#define LED2_PIN 41
#undef  BOOT_PIN      // Arduino-ESP32 core 3.x đã định nghĩa sẵn BOOT_PIN (GPIO0 trên S3)
#define BOOT_PIN 0

#define WIFI_CONNECT_TIMEOUT_MS 10000   // CONNECTING -> FAILED sau 10 s (checkpoint D6)
#define AP_GRACE_MS             10000   // Bài 4: giữ AP 10 s sau khi STA có IP rồi mới tắt

String mainPage();
String settingsPage();
String sensorsJson();

void startAP();
void setupServer();
void connectToWiFi();

void main_server_task(void *pvParameters);

#endif
