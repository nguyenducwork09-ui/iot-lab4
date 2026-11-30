#ifndef __COREIOT_H__
#define __COREIOT_H__

#include "global.h"

// Chờ semaphore "Internet sẵn sàng", rồi gửi telemetry trung bình + cảnh báo lên CoreIOT.
// Đây là tác vụ DUY NHẤT tạo và dùng MQTT client.
void internet_task(void *pvParameters);

#endif
