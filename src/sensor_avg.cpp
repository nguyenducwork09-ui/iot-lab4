#include "sensor_avg.h"

static float temp_buf[AVG_N], hum_buf[AVG_N];
static int buf_idx = 0, buf_count = 0;

SemaphoreHandle_t xSensorMutex = NULL;

void addSample(float t, float h)
{
  xSemaphoreTake(xSensorMutex, portMAX_DELAY);
  temp_buf[buf_idx] = t;
  hum_buf[buf_idx]  = h;
  buf_idx = (buf_idx + 1) % AVG_N;          // bộ đệm vòng: ghi đè mẫu cũ nhất
  if (buf_count < AVG_N) buf_count++;
  xSemaphoreGive(xSensorMutex);
}

bool getAverage(float *t_avg, float *h_avg)
{
  if (t_avg == NULL || h_avg == NULL) return false;
  xSemaphoreTake(xSensorMutex, portMAX_DELAY);
  int n = buf_count;
  float st = 0, sh = 0;
  // Khi chưa đầy, các mẫu hợp lệ luôn nằm ở chỉ số 0..n-1; khi đầy thì n == AVG_N.
  for (int i = 0; i < n; i++) {
    st += temp_buf[i];
    sh += hum_buf[i];
  }
  xSemaphoreGive(xSensorMutex);

  if (n == 0) return false;                 // không chia cho 0, không trả về 0 giả
  *t_avg = st / n;
  *h_avg = sh / n;
  return true;
}

int getSampleCount()
{
  xSemaphoreTake(xSensorMutex, portMAX_DELAY);
  int n = buf_count;
  xSemaphoreGive(xSensorMutex);
  return n;
}
