// Phân mức nhiệt độ / độ ẩm trên ESP32 (Bài 3) và sự kiện "Nguy hiểm" cho CoreIOT (Bài 5).
#ifndef __LEVELS_H__
#define __LEVELS_H__

#include "global.h"
#include "thresholds.h"

enum TempLevel { TEMP_NORMAL, TEMP_CAUTION, TEMP_WARNING, TEMP_DANGER };

// Thứ tự theo trục giá trị (khô < bình thường < ẩm < nguy hiểm) để tính hysteresis.
enum HumLevel { HUM_DRY, HUM_OK, HUM_HUMID, HUM_DANGER };

// ---- Hàm thuần (không trạng thái) ----
TempLevel   tempLevelRaw(float t);
HumLevel    humLevelRaw(float h);
const char *tempLevelName(TempLevel l);   // "normal" | "caution" | "warning" | "danger"
const char *humLevelName(HumLevel l);     // "ok" | "dry" | "humid" | "danger"
const char *humLevel(float h);            // Bài 3 yêu cầu 1: mức theo ngưỡng, không trễ

// ---- Hysteresis: tăng mức nghiêm trọng ngay, giảm mức phải vượt ngưỡng thêm *_HYST ----
TempLevel tempLevelHyst(float t, TempLevel prev);
HumLevel  humLevelHyst(float h, HumLevel prev);

// ---- Trạng thái mức hiện tại (chỉ sensor_task gọi updateLevels) ----
void updateLevels(float t_avg, float h_avg);   // in log khi đổi mức, đẩy cảnh báo vào hàng đợi
void getLevels(TempLevel *t, HumLevel *h);

// ---- Sự kiện "bước vào mức Nguy hiểm" (Bài 5) ----
enum AlertKind : uint8_t { ALERT_TEMP, ALERT_HUM };
struct DangerAlert {
  AlertKind kind;
  float     value;     // giá trị trung bình tại thời điểm bước vào Nguy hiểm
  uint32_t  at_ms;     // millis() lúc xảy ra
};
#define ALERT_QUEUE_LEN 4
extern QueueHandle_t xAlertQueue;   // tạo trong setup(); sensor_task gửi, internet_task nhận

#endif
