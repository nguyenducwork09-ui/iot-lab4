#include "coreiot.h"
#include "coreiot_config.h"
#include "sensor_avg.h"
#include "levels.h"
#include <WiFi.h>
#include <PubSubClient.h>

// ---------------------------------------------------------------------------
// Gửi 1 bản tin telemetry: giá trị trung bình (Bài 1) + mức (Bài 2/3, tính trên ESP32)
// ---------------------------------------------------------------------------
static bool publishTelemetry(PubSubClient &mqtt)
{
  float t, h;
  if (!getAverage(&t, &h)) {
    Serial.println("[MQTT] no sample yet, telemetry skipped");
    return true;                         // không phải lỗi kết nối
  }
  TempLevel tl;
  HumLevel  hl;
  getLevels(&tl, &hl);

  char payload[160];
  snprintf(payload, sizeof(payload),
           "{\"temperature\":%.2f,\"humidity\":%.2f,\"temp_level\":\"%s\",\"hum_level\":\"%s\"}",
           t, h, tempLevelName(tl), humLevelName(hl));

  bool ok = mqtt.publish(COREIOT_TELEMETRY_TOPIC, payload);
  Serial.printf("[MQTT] telemetry %s %s\n", ok ? "sent" : "FAILED", payload);
  return ok;
}

// ---------------------------------------------------------------------------
// Gửi các cảnh báo đang chờ. Sự kiện do sensor_task tạo ra đúng 1 lần khi BƯỚC VÀO
// mức Nguy hiểm; ở đây chỉ lấy khỏi hàng đợi SAU KHI publish thành công, nên cảnh báo
// xảy ra lúc offline (AP mode / mất broker) sẽ được gửi ở lần kết nối kế tiếp.
// ---------------------------------------------------------------------------
static void sendPendingAlerts(PubSubClient &mqtt)
{
  DangerAlert a;
  while (xQueuePeek(xAlertQueue, &a, 0) == pdTRUE) {
    bool is_temp = (a.kind == ALERT_TEMP);
    uint32_t age_s = (millis() - a.at_ms) / 1000;

    char payload[200];
    snprintf(payload, sizeof(payload),
             "{\"alert\":\"%s\",\"alert_value\":%.2f,"
             "\"alert_msg\":\"%s DANGER: %.1f %s (>= %.0f)\",\"alert_age_s\":%lu}",
             is_temp ? "temperature_danger" : "humidity_danger", a.value,
             is_temp ? "Temperature" : "Humidity", a.value, is_temp ? "C" : "%",
             is_temp ? T_DANGER : H_DANGER, (unsigned long)age_s);

    if (!mqtt.publish(COREIOT_TELEMETRY_TOPIC, payload)) {
      Serial.println("[MQTT] alert publish FAILED, will retry");
      return;                            // giữ lại trong hàng đợi
    }
    xQueueReceive(xAlertQueue, &a, 0);   // chỉ xoá khi đã gửi được
    Serial.printf("[MQTT] ALERT sent %s\n", payload);
  }
}

// ---------------------------------------------------------------------------
// Một "phiên" online: chạy tới khi isWifiConnected = false (nhấn BOOT -> startAP()).
// ---------------------------------------------------------------------------
static void runOnlineSession(PubSubClient &mqtt, const String &client_id)
{
  uint32_t retry_delay  = 0;             // 0 = thử kết nối ngay
  uint32_t last_attempt = 0;
  uint32_t last_publish = 0;
  bool     link_down_logged = false;

  while (isWifiConnected) {
    // Wi-Fi rớt nhưng chưa về AP (router tắt...): core tự kết nối lại, ta chỉ tạm dừng gửi.
    if (WiFi.status() != WL_CONNECTED) {
      if (!link_down_logged) {
        Serial.println("[MQTT] Wi-Fi link down, pausing uploads");
        link_down_logged = true;
      }
      if (mqtt.connected()) mqtt.disconnect();
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    link_down_logged = false;

    if (!mqtt.connected()) {
      // Mất broker nhưng Wi-Fi vẫn còn: thử lại với back-off tăng dần, không spam broker.
      if (millis() - last_attempt >= retry_delay) {
        Serial.printf("[MQTT] connecting to %s:%d ...\n", COREIOT_HOST, COREIOT_PORT);
        bool ok = mqtt.connect(client_id.c_str(), COREIOT_TOKEN, nullptr);  // token = username
        last_attempt = millis();
        if (ok) {
          Serial.println("[MQTT] connected to CoreIOT");
          retry_delay  = 0;
          last_publish = millis() - PUBLISH_PERIOD_MS;   // gửi ngay bản tin đầu tiên
        } else {
          retry_delay = retry_delay ? min<uint32_t>(retry_delay * 2, MQTT_BACKOFF_MAX_MS)
                                    : MQTT_BACKOFF_MIN_MS;
          Serial.printf("[MQTT] connect failed (state=%d), retry in %lu s\n",
                        mqtt.state(), (unsigned long)(retry_delay / 1000));
        }
      }
    } else {
      mqtt.loop();                       // keep-alive (PINGREQ) + nhận gói đến
      sendPendingAlerts(mqtt);
      if (millis() - last_publish >= PUBLISH_PERIOD_MS) {
        last_publish = millis();
        publishTelemetry(mqtt);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(INTERNET_LOOP_MS));
  }
}

void internet_task(void *pvParameters)
{
  // MQTT client là biến cục bộ của task này => không task nào khác chạm vào được.
  WiFiClient   net;
  PubSubClient mqtt(net);
  mqtt.setServer(COREIOT_HOST, COREIOT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(MQTT_KEEPALIVE_S);
  mqtt.setSocketTimeout(MQTT_SOCKET_TIMEOUT_S);

  String client_id = "yolouno-lab4-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  bool token_set = strcmp(COREIOT_TOKEN, "<TOKEN>") != 0;

  while (1) {
    // Bị chặn tại đây (0 % CPU) cho đến khi main_server_task gọi xSemaphoreGive()
    if (xSemaphoreTake(xBinarySemaphoreInternet, portMAX_DELAY) != pdTRUE) continue;
    Serial.println("[NET] Internet ready");

    if (!token_set) {
      Serial.println("[MQTT] COREIOT_TOKEN chua duoc cau hinh (include/coreiot_config.h)");
      continue;
    }

    runOnlineSession(mqtt, client_id);

    // isWifiConnected == false: dừng gọn gàng rồi quay lại chờ semaphore
    if (mqtt.connected()) mqtt.disconnect();
    net.stop();
    Serial.println("[MQTT] stopped (AP mode) - waiting for next connection");
  }
}
