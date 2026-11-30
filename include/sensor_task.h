#ifndef __SENSOR_TASK_H__
#define __SENSOR_TASK_H__

#include "global.h"

// Chọn nguồn dữ liệu bằng -D SENSOR_MODE=... trong platformio.ini
#define SENSOR_SIM_RANGE 0   // ngẫu nhiên trong [SIM_T_MIN, SIM_T_MIN + SIM_T_SPAN) ...
#define SENSOR_SIM_SWEEP 1   // quét chậm lên/xuống qua cả 4 mức, kèm nhiễu
#define SENSOR_DHT20     2   // cảm biến thật

#ifndef SENSOR_MODE
#define SENSOR_MODE SENSOR_SIM_RANGE
#endif

// Khoảng cho SENSOR_SIM_RANGE (mặc định giống manual: 28..31 °C, 60..65 %).
// Bài 2 bước 4: ví dụ đặt -D SIM_T_MIN=38 -D SIM_T_SPAN=4 để thử mức Cảnh báo/Nguy hiểm.
#ifndef SIM_T_MIN
#define SIM_T_MIN 28.0
#endif
#ifndef SIM_T_SPAN
#define SIM_T_SPAN 3.0
#endif
#ifndef SIM_H_MIN
#define SIM_H_MIN 60.0
#endif
#ifndef SIM_H_SPAN
#define SIM_H_SPAN 5.0
#endif

#define SENSOR_PERIOD_MS 2000      // mỗi 2 s một mẫu => cửa sổ trung bình 20 s
#define DHT20_SDA 11
#define DHT20_SCL 12

void sensor_task(void *pvParameters);

#endif
