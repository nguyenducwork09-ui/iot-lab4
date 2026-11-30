// Trung bình trượt AVG_N mẫu (Bài 1) — cần cho Bài 3 và Bài 5.
// Ghi bởi sensor_task, đọc bởi main_server_task và internet_task => bảo vệ bằng mutex.
#ifndef __SENSOR_AVG_H__
#define __SENSOR_AVG_H__

#include "global.h"

#define AVG_N 10

extern SemaphoreHandle_t xSensorMutex;   // tạo trong setup() bằng xSemaphoreCreateMutex()

void addSample(float t, float h);
bool getAverage(float *t_avg, float *h_avg);   // false nếu chưa có mẫu nào
int  getSampleCount();                          // 0..AVG_N

#endif
