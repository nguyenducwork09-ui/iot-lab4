#ifndef __GLOBAL_H__
#define __GLOBAL_H__

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"

// Giá trị cảm biến THÔ mới nhất (do sensor_task ghi).
// Dashboard và CoreIOT dùng giá trị trung bình trượt (sensor_avg.h), không dùng 2 biến này.
extern float glob_temperature;
extern float glob_humidity;

// Thông tin đăng nhập AP của chính ESP32
extern String ssid;
extern String password;

// Thông tin đăng nhập router lấy từ trang /settings
extern String wifi_ssid;
extern String wifi_password;

// Trạng thái mạng dùng chung với các tác vụ khác
extern bool isWifiConnected;
extern SemaphoreHandle_t xBinarySemaphoreInternet;

#endif
