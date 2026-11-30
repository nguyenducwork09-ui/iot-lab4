#include "global.h"

float glob_temperature = 0;
float glob_humidity    = 0;

String ssid     = "ESP32-TEAM01";   // Tên AP: đổi TEAM01 thành số nhóm của bạn
String password = "12345678";       // >= 8 ký tự, nếu không softAP() thất bại

String wifi_ssid     = "";          // được đặt bởi /connect
String wifi_password = "";

bool isWifiConnected = false;
SemaphoreHandle_t xBinarySemaphoreInternet = NULL;  // được tạo trong setup()
