#include "sensor_task.h"
#include "sensor_avg.h"
#include "levels.h"

#if SENSOR_MODE == SENSOR_DHT20
#include <Wire.h>
#include <DHT20.h>
static DHT20 dht20(&Wire);
#endif

#if SENSOR_MODE == SENSOR_SIM_SWEEP
// Sóng tam giác 0..1..0 với chu kỳ `period` mẫu.
static float triangle(uint32_t step, uint32_t period)
{
  float x = (float)(step % period) / period;   // 0..1
  return x < 0.5f ? 2.0f * x : 2.0f * (1.0f - x);
}
#endif

// Đọc một mẫu. Trả về false nếu đọc lỗi (mẫu lỗi KHÔNG được đưa vào trung bình).
static bool readSample(float *t, float *h)
{
#if SENSOR_MODE == SENSOR_DHT20
  if (dht20.read() != DHT20_OK) return false;
  *t = dht20.getTemperature();
  *h = dht20.getHumidity();
  return !(isnan(*t) || isnan(*h));

#elif SENSOR_MODE == SENSOR_SIM_SWEEP
  // Nhiệt độ 26..44 °C (chu kỳ 90 mẫu = 3 phút), độ ẩm 22..78 % (chu kỳ 120 mẫu = 4 phút).
  // Hai chu kỳ khác nhau nên các tổ hợp mức thay đổi; nhiễu giúp thấy tác dụng hysteresis.
  static uint32_t step = 0;
  *t = 26.0f + 18.0f * triangle(step, 90)  + random(-50, 51) / 100.0f;   // ±0.5 °C
  *h = 22.0f + 56.0f * triangle(step, 120) + random(-150, 151) / 100.0f; // ±1.5 %
  step++;
  return true;

#else  // SENSOR_SIM_RANGE
  *t = SIM_T_MIN + random(0, (long)(SIM_T_SPAN * 100)) / 100.0f;
  *h = SIM_H_MIN + random(0, (long)(SIM_H_SPAN * 100)) / 100.0f;
  return true;
#endif
}

void sensor_task(void *pvParameters)
{
#if SENSOR_MODE == SENSOR_DHT20
  Wire.begin(DHT20_SDA, DHT20_SCL);
  if (!dht20.begin()) Serial.println("[SENSOR] DHT20 not found (check I2C port)");
#endif

  while (1) {
    float t, h;
    if (readSample(&t, &h)) {
      glob_temperature = t;               // giữ biến thô cho tương thích với manual
      glob_humidity    = h;
      addSample(t, h);                    // Bài 1: đưa vào bộ đệm vòng (có mutex)

      float t_avg, h_avg;
      if (getAverage(&t_avg, &h_avg)) {
        Serial.printf("[SENSOR] raw T=%.2f H=%.2f | avg(%d) T=%.2f H=%.2f\n",
                      t, h, getSampleCount(), t_avg, h_avg);
        updateLevels(t_avg, h_avg);       // Bài 3 + 5: mức có hysteresis, sự kiện Nguy hiểm
      }
    } else {
      Serial.println("[SENSOR] read failed, sample skipped");
    }
    vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
  }
}
