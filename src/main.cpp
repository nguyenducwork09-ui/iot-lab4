#include "global.h"
#include "mainserver.h"
#include "sensor_avg.h"
#include "sensor_task.h"
#include "levels.h"
#include "coreiot.h"

void setup()
{
  Serial.begin(115200);

  // 1) Tạo mọi đối tượng đồng bộ TRƯỚC khi bất kỳ tác vụ nào sử dụng chúng
  xBinarySemaphoreInternet = xSemaphoreCreateBinary();                    // "Internet sẵn sàng"
  xSensorMutex             = xSemaphoreCreateMutex();                     // bộ đệm trung bình
  xAlertQueue              = xQueueCreate(ALERT_QUEUE_LEN, sizeof(DangerAlert)); // cảnh báo

  // 2) Khởi động các tác vụ
  xTaskCreate(main_server_task, "server",   8192, NULL, 2, NULL);
  xTaskCreate(internet_task,    "internet", 8192, NULL, 1, NULL);
  xTaskCreate(sensor_task,      "sensor",   4096, NULL, 1, NULL);
}

void loop() { vTaskDelay(pdMS_TO_TICKS(1000)); }   // không có gì để làm
