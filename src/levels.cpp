#include "levels.h"

QueueHandle_t xAlertQueue = NULL;

// Trạng thái mức hiện tại. Chỉ sensor_task ghi; server/internet task đọc qua getLevels().
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static TempLevel s_temp_level = TEMP_NORMAL;
static HumLevel  s_hum_level  = HUM_OK;
static bool      s_initialized = false;

// ======================= Hàm thuần =======================
TempLevel tempLevelRaw(float t)
{
  if (t >= T_DANGER)  return TEMP_DANGER;
  if (t >= T_WARNING) return TEMP_WARNING;
  if (t >= T_CAUTION) return TEMP_CAUTION;
  return TEMP_NORMAL;
}

HumLevel humLevelRaw(float h)
{
  if (h >= H_DANGER) return HUM_DANGER;
  if (h >= H_HUMID)  return HUM_HUMID;
  if (h <  H_DRY)    return HUM_DRY;
  return HUM_OK;
}

const char *tempLevelName(TempLevel l)
{
  switch (l) {
    case TEMP_CAUTION: return "caution";
    case TEMP_WARNING: return "warning";
    case TEMP_DANGER:  return "danger";
    default:           return "normal";
  }
}

const char *humLevelName(HumLevel l)
{
  switch (l) {
    case HUM_DRY:    return "dry";
    case HUM_HUMID:  return "humid";
    case HUM_DANGER: return "danger";
    default:         return "ok";
  }
}

const char *humLevel(float h) { return humLevelName(humLevelRaw(h)); }

// ======================= Hysteresis =======================
// Quy tắc: mức NGHIÊM TRỌNG HƠN được nhận ngay khi chạm ngưỡng (an toàn trước),
// còn muốn GIẢM mức thì giá trị phải vượt qua ngưỡng thêm một khoảng *_HYST.
// Ví dụ độ ẩm: vào "humid" tại 60 %, nhưng chỉ về "ok" khi < 59 %.
TempLevel tempLevelHyst(float t, TempLevel prev)
{
  TempLevel raw = tempLevelRaw(t);
  if (raw >= prev) return raw;                       // giữ nguyên hoặc tăng mức: ngay lập tức
  TempLevel lowered = tempLevelRaw(t + T_HYST);      // giảm mức: phải thấp hơn ngưỡng T_HYST
  return (lowered < prev) ? lowered : prev;
}

static int distFromOk(HumLevel l) { return abs((int)l - (int)HUM_OK); }

HumLevel humLevelHyst(float h, HumLevel prev)
{
  HumLevel raw = humLevelRaw(h);
  if (raw == prev || distFromOk(raw) > distFromOk(prev))
    return raw;                                      // giữ nguyên hoặc xa "ok" hơn: ngay lập tức
  // Tiến về "ok": dịch giá trị về phía mức cũ thêm H_HYST rồi phân mức lại.
  //   prev ở phía ẩm (humid/danger) -> h + H_HYST ; prev = dry -> h - H_HYST
  float shifted = (prev > HUM_OK) ? h + H_HYST : h - H_HYST;
  return humLevelRaw(shifted);
}

// ======================= Trạng thái + sự kiện =======================
static void pushAlert(AlertKind kind, float value)
{
  if (xAlertQueue == NULL) return;
  DangerAlert a = { kind, value, (uint32_t)millis() };
  if (xQueueSend(xAlertQueue, &a, 0) != pdTRUE)      // không chặn sensor_task
    Serial.println("[ALERT] queue full, alert dropped");
  else
    Serial.printf("[ALERT] %s entered DANGER (%.2f) -> queued for CoreIOT\n",
                  kind == ALERT_TEMP ? "temperature" : "humidity", value);
}

void updateLevels(float t_avg, float h_avg)
{
  bool first = !s_initialized;
  TempLevel old_t = s_temp_level;
  HumLevel  old_h = s_hum_level;

  TempLevel new_t = first ? tempLevelRaw(t_avg) : tempLevelHyst(t_avg, old_t);
  HumLevel  new_h = first ? humLevelRaw(h_avg)  : humLevelHyst(h_avg, old_h);

  portENTER_CRITICAL(&s_mux);
  s_temp_level  = new_t;
  s_hum_level   = new_h;
  s_initialized = true;
  portEXIT_CRITICAL(&s_mux);

  // Bài 3 yêu cầu 4: chỉ in khi mức thay đổi (cộng một dòng khởi tạo lúc có mẫu đầu tiên)
  if (first) {
    Serial.printf("[TEMP] level %s (init, %.1f C)\n", tempLevelName(new_t), t_avg);
    Serial.printf("[HUM] level %s (init, %.1f %%)\n", humLevelName(new_h), h_avg);
  } else {
    if (new_t != old_t)
      Serial.printf("[TEMP] level %s -> %s (%.1f C)\n",
                    tempLevelName(old_t), tempLevelName(new_t), t_avg);
    if (new_h != old_h)
      Serial.printf("[HUM] level %s -> %s (%.1f %%)\n",
                    humLevelName(old_h), humLevelName(new_h), h_avg);
  }

  // Bài 5: phát sự kiện đúng MỘT lần khi vừa bước vào Nguy hiểm (sườn lên).
  // Nhờ hysteresis, giá trị dao động quanh ngưỡng không tạo ra nhiều sự kiện.
  if (new_t == TEMP_DANGER && (first || old_t != TEMP_DANGER)) pushAlert(ALERT_TEMP, t_avg);
  if (new_h == HUM_DANGER  && (first || old_h != HUM_DANGER))  pushAlert(ALERT_HUM,  h_avg);
}

void getLevels(TempLevel *t, HumLevel *h)
{
  portENTER_CRITICAL(&s_mux);
  *t = s_temp_level;
  *h = s_hum_level;
  portEXIT_CRITICAL(&s_mux);
}
