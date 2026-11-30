// Cấu hình kết nối CoreIOT (ThingsBoard MQTT API).
// ⚠ Dán access token THẬT của device vào COREIOT_TOKEN trước khi nạp,
//   nhưng KHÔNG chia sẻ/commit file này và không dán token vào prompt AI.
#ifndef __COREIOT_CONFIG_H__
#define __COREIOT_CONFIG_H__

#define COREIOT_HOST  "app.coreiot.io"
#define COREIOT_PORT  1883
#define COREIOT_TOKEN "<TOKEN>"          // <- thay bằng access token của device

#define COREIOT_TELEMETRY_TOPIC "v1/devices/me/telemetry"

#define PUBLISH_PERIOD_MS     10000      // gửi telemetry mỗi 10 s
#define MQTT_BACKOFF_MIN_MS    1000      // back-off kết nối lại broker: 1, 2, 4, ... 60 s
#define MQTT_BACKOFF_MAX_MS   60000
#define MQTT_SOCKET_TIMEOUT_S     5      // tối đa ~5 s chặn cho mỗi lần thử kết nối
#define MQTT_KEEPALIVE_S         30
#define INTERNET_LOOP_MS        100      // chu kỳ vòng lặp của internet_task khi đang online

#endif
