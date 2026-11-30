#include "mainserver.h"
#include "sensor_avg.h"
#include "levels.h"
#include "thresholds.h"
#include "logo.h"

bool led1_state = false;
bool led2_state = false;
bool isAPMode = true;

WebServer server(80);

unsigned long connect_start_ms = 0;

// ===== Bài 4: máy trạng thái cấu hình Wi-Fi (AP được giữ trong lúc STA thử kết nối) =====
//   IDLE (WIFI_AP) --/connect--> CONNECTING (WIFI_AP_STA)
//   CONNECTING --WL_CONNECTED--> CONNECTED (AP_STA, giữ AP thêm AP_GRACE_MS) --> chỉ WIFI_STA
//   CONNECTING --quá 10 s-----> FAILED (WIFI_AP, AP không hề tắt) --/connect--> CONNECTING
//   bất kỳ trạng thái nào --BOOT--> IDLE (WIFI_AP)
enum WifiSetupState { WS_IDLE, WS_CONNECTING, WS_CONNECTED, WS_FAILED };
static WifiSetupState wifiSetupState = WS_IDLE;
static String         wifiSetupIP    = "";
static const char    *wifiFailReason = "";
static bool           apShutdownPending = false;
static unsigned long  ap_grace_start_ms = 0;

static const char *wifiSetupStateName(WifiSetupState s)
{
  switch (s) {
    case WS_CONNECTING: return "connecting";
    case WS_CONNECTED:  return "connected";
    case WS_FAILED:     return "failed";
    default:            return "idle";
  }
}

// Escape tối thiểu để SSID do người dùng nhập không làm hỏng JSON
static String jsonEscape(const String &s)
{
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) out += ' ';
    else out += c;
  }
  return out;
}

// ========== Dữ liệu cảm biến dạng JSON ==========
// Dùng chung cho /sensors và lần hiển thị đầu tiên của mainPage() => 1 nguồn duy nhất.
// Ví dụ: {"temp":29.50,"hum":64.20,"hum_level":"humid"}   (temp/hum = TB của 10 mẫu)
String sensorsJson()
{
  float t = 0, h = 0;
  bool has = getAverage(&t, &h);          // Bài 1: giá trị trung bình, không phải thô
  TempLevel tl;
  HumLevel  hl;
  getLevels(&tl, &hl);                    // Bài 3: mức độ ẩm do ESP32 quyết định (có hysteresis)

  String json = "{\"temp\":";
  json += has ? String(t, 2) : String("null");
  json += ",\"hum\":";
  json += has ? String(h, 2) : String("null");
  json += ",\"hum_level\":\"";
  json += humLevelName(hl);
  json += "\"}";
  return json;
}

String mainPage()
{
  float t = 0, h = 0;
  bool has = getAverage(&t, &h);
  String temp = has ? String(t, 2) : String("--");
  String hum  = has ? String(h, 2) : String("--");
  String led1 = led1_state ? "ON" : "OFF";
  String led2 = led2_state ? "ON" : "OFF";

  String page;
  page.reserve(sizeof(LOGO_DATA_URI) + 7000);

  page += R"rawliteral(
  <!DOCTYPE html>
  <html lang="vi">
  <head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32 Dashboard</title>
    <style>
      body {
        font-family: "Segoe UI", Arial, sans-serif;
        background: #f2f3f5;
        color: #333;
        text-align: center;
        margin: 0;
        height: 100vh;
        display: flex;
        flex-direction: column;
        align-items: center;
        justify-content: center;
      }

      .logo {
        width: 220px;
        height: 90px;
        border-radius: 20px;
        box-shadow: 0 4px 10px rgba(0,0,0,0.2);
        margin-bottom: 25px;
        background: #f2f3f5;
        object-fit: contain;
        padding: 10px 15px;
      }

      .container {
        background: linear-gradient(135deg, #1e90ff, #00bfff);
        padding: 35px 45px;
        border-radius: 20px;
        box-shadow: 0 4px 25px rgba(0,0,0,0.15);
        width: 90%;
        max-width: 400px;
        color: #fff;
        backdrop-filter: blur(6px);
      }

      h1 {
        font-size: 1.8em;
        margin-bottom: 20px;
      }

      .sensor {
        font-size: 1.1em;
        margin: 10px 0;
      }

      .sensor span {
        font-weight: bold;
        color: #00ffcc;
        text-shadow: 0 1px 2px rgba(0,0,0,0.35);
      }

      .sensor .avg {
        font-size: 0.75em;
        opacity: 0.85;
      }

      .sensor .lvl {
        font-size: 0.85em;
        margin-left: 4px;
      }

      button {
        margin: 10px;
        background: #00ffcc;
        color: #000;
        font-weight: bold;
        border: none;
        border-radius: 20px;
        padding: 10px 20px;
        cursor: pointer;
        transition: all 0.3s;
        font-size: 1em;
      }

      button:hover {
        background: #00e0b0;
        transform: scale(1.05);
      }

      #settings {
        background: #f2f3f5;
        color: #007bff;
        font-weight: bold;
      }

      #settings:hover {
        background: #e6f3ff;
      }
    </style>
  </head>

  <body>
    <img src=")rawliteral";
  page += LOGO_DATA_URI;
  page += R"rawliteral(" alt="Project Icon" class="logo">
    <div class="container">
      <h1>📊 ESP32 Dashboard</h1>
      <div class="sensor">
        🌡️ Nhiệt độ <small class="avg">(TB của 10)</small>:
        <span id="temp_icon"></span><span id="temp">)rawliteral";
  page += temp;
  page += R"rawliteral(</span> &deg;C <span id="temp_label" class="lvl"></span>
      </div>
      <div class="sensor">
        💧 Độ ẩm <small class="avg">(TB của 10)</small>:
        <span id="hum_icon"></span><span id="hum">)rawliteral";
  page += hum;
  page += R"rawliteral(</span> % <span id="hum_label" class="lvl"></span>
      </div>

      <div>
        <button onclick='toggleLED(1)'>💡 LED1: <span id="l1">)rawliteral";
  page += led1;
  page += R"rawliteral(</span></button>
        <button onclick='toggleLED(2)'>💡 LED2: <span id="l2">)rawliteral";
  page += led2;
  page += R"rawliteral(</span></button>
      </div>

      <button id="settings" onclick="window.location='/settings'">⚙️ Cài đặt</button>
    </div>

    <script>
      // ===== Bài 2: ngưỡng nhiệt độ — định nghĩa MỘT lần duy nhất =====
      // (các con số được ESP32 chèn vào từ thresholds.h: T_CAUTION, T_WARNING, T_DANGER)
      const T_LIMIT = { caution: )rawliteral";
  page += String(T_CAUTION, 1);
  page += ", warning: ";
  page += String(T_WARNING, 1);
  page += ", danger: ";
  page += String(T_DANGER, 1);
  page += R"rawliteral( };
      const POLL_MS   = 3000;   // chu kỳ HTTP polling /sensors
      const DECIMALS  = 2;
      const WARN_ICON = '⚠ ';

      // Màu / biểu tượng / nhãn theo bảng ngưỡng
      const TEMP_STYLE = {
        normal:  { color: '#00FFCC', icon: '',        label: 'Bình thường' },
        caution: { color: '#FFE066', icon: '',        label: 'Chú ý' },
        warning: { color: '#FF9F43', icon: WARN_ICON, label: 'Cảnh báo' },
        danger:  { color: '#FF4D4D', icon: WARN_ICON, label: 'Nguy hiểm' }
      };

      // ===== Bài 3: mức độ ẩm do ESP32 quyết định (d.hum_level) =====
      // Trình duyệt KHÔNG so sánh ngưỡng độ ẩm, chỉ ánh xạ tên mức -> cách hiển thị.
      const HUM_STYLE = {
        ok:     { color: '#00FFCC', icon: '',        label: 'Bình thường' },
        dry:    { color: '#FFE066', icon: '',        label: 'Chú ý (khô)' },
        humid:  { color: '#FF9F43', icon: WARN_ICON, label: 'Cảnh báo (ẩm)' },
        danger: { color: '#FF4D4D', icon: WARN_ICON, label: 'Nguy hiểm' }
      };

      // Bài 2: mức nhiệt độ được xác định trên trình duyệt
      function tempLevel(t) {
        if (t >= T_LIMIT.danger)  return 'danger';
        if (t >= T_LIMIT.warning) return 'warning';
        if (t >= T_LIMIT.caution) return 'caution';
        return 'normal';
      }

      // Tô màu giá trị, hiện ⚠ phía trước và nhãn mức phía sau
      function paint(id, value, style) {
        const val  = document.getElementById(id);
        const icon = document.getElementById(id + '_icon');
        const lbl  = document.getElementById(id + '_label');
        if (value === null) {               // ESP32 chưa có mẫu nào
          val.innerText = '--'; icon.innerText = ''; lbl.innerText = '';
          val.style.color = '';               // về màu mặc định của CSS
          return;
        }
        val.innerText  = value.toFixed(DECIMALS);
        icon.innerText = style.icon;
        lbl.innerText  = style.label;
        val.style.color = icon.style.color = lbl.style.color = style.color;
      }

      function render(d) {
        paint('temp', d.temp, d.temp === null ? TEMP_STYLE.normal : TEMP_STYLE[tempLevel(d.temp)]);
        paint('hum',  d.hum,  HUM_STYLE[d.hum_level] || HUM_STYLE.ok);
      }

      function toggleLED(id) {
        fetch('/toggle?led='+id)
          .then(response=>response.json())
          .then(json=>{
            document.getElementById('l1').innerText=json.led1;
            document.getElementById('l2').innerText=json.led2;
          });
      }

      // Lần hiển thị đầu tiên: cùng JSON với /sensors, do ESP32 chèn vào lúc tạo trang
      render()rawliteral";
  page += sensorsJson();
  page += R"rawliteral();

      // Callback của setInterval: lấy /sensors, chọn mức theo d.temp, tô màu, ⚠, nhãn
      setInterval(()=>{
        fetch('/sensors')
          .then(res=>res.json())
          .then(d=>render(d))
          .catch(()=>{});                   // mất kết nối tạm thời: giữ giá trị cũ
      }, POLL_MS);
    </script>
  </body>
  </html>
  )rawliteral";
  return page;
}

String settingsPage()
{
  String page;
  page.reserve(sizeof(LOGO_DATA_URI) + 4000);

  page += R"rawliteral(
  <!DOCTYPE html>
  <html lang="vi">
  <head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Wi-Fi Settings</title>
    <style>
      body {
        font-family: "Segoe UI", Arial, sans-serif;
        background: #f2f3f5;
        color: #333;
        text-align: center;
        margin: 0;
        height: 100vh;
        display: flex;
        flex-direction: column;
        align-items: center;
        justify-content: center;
      }

      .logo {
        width: 220px;
        height: 90px;
        border-radius: 20px;
        box-shadow: 0 4px 10px rgba(0,0,0,0.2);
        margin-bottom: 25px;
        background: #f2f3f5;
        object-fit: contain;
        padding: 10px 15px;
      }

      .container {
        background: linear-gradient(135deg, #1e90ff, #00bfff);
        padding: 35px 45px;
        border-radius: 20px;
        box-shadow: 0 4px 25px rgba(0,0,0,0.15);
        width: 90%;
        max-width: 400px;
        color: #f2f3f5;
        backdrop-filter: blur(6px);
      }

      h1 {
        font-size: 1.8em;
        margin-bottom: 20px;
      }

      input[type=text], input[type=password] {
        width: 100%;
        padding: 10px;
        border: none;
        border-radius: 10px;
        font-size: 1em;
        box-sizing: border-box;
        margin-bottom: 15px;
        outline: none;
      }

      button {
        margin-top: 10px;
        background: #00ffcc;
        color: #000;
        font-weight: bold;
        border: none;
        border-radius: 25px;
        padding: 10px 20px;
        cursor: pointer;
        transition: all 0.3s;
        font-size: 1em;
      }

      button:hover {
        background: #00e0b0;
        transform: scale(1.05);
      }

      #back {
        background: #f2f3f5;
        color: #007bff;
        margin-left: 5px;
      }

      #back:hover {
        background: #e6f3ff;
      }

      #msg {
        margin-top: 10px;
        font-weight: 500;
      }
    </style>
  </head>

  <body>
    <img src=")rawliteral";
  page += LOGO_DATA_URI;
  page += R"rawliteral(" alt="Project Icon" class="logo">
    <div class="container">
      <h1>⚙️ Cấu hình Wi-Fi</h1>
      <form id="wifiForm">
        <input name="ssid" id="ssid" type="text" placeholder="Tên Wi-Fi (SSID)" required><br>
        <input name="password" id="pass" type="password" placeholder="Mật khẩu (bỏ trống nếu không có)"><br><br>
        <button type="submit">Kết nối</button>
        <button type="button" id="back" onclick="window.location='/'">Quay lại</button>
      </form>
      <div id="msg"></div>
    </div>

    <script>
      // ===== Bài 4: /connect trả lời ngay, kết quả được hỏi vòng qua /connect-status =====
      const STATUS_POLL_MS = 1000;
      const REASON_TEXT = {
        no_ssid:     'không tìm thấy mạng (sai SSID hoặc mạng 5 GHz)',
        auth_failed: 'sai mật khẩu',
        timeout:     'hết thời gian chờ',
        empty_ssid:  'chưa nhập SSID',
        busy:        'đang có một yêu cầu kết nối khác'
      };
      const msgBox = document.getElementById('msg');
      let pollTimer = null;

      function stopPolling() { if (pollTimer) { clearInterval(pollTimer); pollTimer = null; } }

      function showStatus(s) {
        if (s.state === 'connecting') {
          msgBox.innerText = '⏳ Đang kết nối tới "' + s.ssid + '"... (AP vẫn hoạt động)';
        } else if (s.state === 'connected') {
          stopPolling();
          msgBox.innerText = '✅ Đã kết nối "' + s.ssid + '"! IP mới: ' + s.ip +
            '\nAP sẽ tắt sau ' + s.ap_off_in + ' s. Hãy chuyển điện thoại sang mạng "' +
            s.ssid + '" rồi mở http://' + s.ip;
        } else if (s.state === 'failed') {
          stopPolling();
          msgBox.innerText = '❌ Kết nối thất bại: ' + (REASON_TEXT[s.reason] || s.reason) +
            '. ESP32 vẫn phát AP, hãy thử lại.';
        }
      }

      function checkStatus() {
        fetch('/connect-status', { cache: 'no-store' })
          .then(r => r.json())
          .then(showStatus)
          .catch(() => {});   // AP đổi kênh theo router có thể làm rớt kết nối vài giây: cứ hỏi tiếp
      }

      document.getElementById('wifiForm').onsubmit = function(e){
        e.preventDefault();
        let ssid = document.getElementById('ssid').value;
        let pass = document.getElementById('pass').value;
        msgBox.innerText = 'Đang gửi yêu cầu...';
        fetch('/connect?ssid='+encodeURIComponent(ssid)+'&pass='+encodeURIComponent(pass))
          .then(r => r.json())
          .then(s => {
            if (s.state === 'failed') { showStatus(s); return; }
            stopPolling();
            pollTimer = setInterval(checkStatus, STATUS_POLL_MS);
            checkStatus();
          })
          .catch(() => { msgBox.innerText = 'Không liên lạc được với ESP32.'; });
      };

      // Tải lại trang giữa chừng vẫn thấy được trạng thái hiện tại
      fetch('/connect-status', { cache: 'no-store' }).then(r => r.json()).then(s => {
        if (s.state === 'connecting') pollTimer = setInterval(checkStatus, STATUS_POLL_MS);
        if (s.state !== 'idle') showStatus(s);
      }).catch(() => {});
    </script>
  </body>
  </html>
  )rawliteral";
  return page;
}

// ========== Handlers ==========
void handleRoot() { server.send(200, "text/html", mainPage()); }

void handleToggle()
{
  int led = server.arg("led").toInt();
  if (led == 1)
  {
    led1_state = !led1_state;
    digitalWrite(LED1_PIN, led1_state ? HIGH : LOW);      // B6
  }
  else if (led == 2)
  {
    led2_state = !led2_state;
    digitalWrite(LED2_PIN, led2_state ? HIGH : LOW);      // B6
  }
  server.send(200, "application/json",
              "{\"led1\":\"" + String(led1_state ? "ON" : "OFF") +
                  "\",\"led2\":\"" + String(led2_state ? "ON" : "OFF") + "\"}");
}

void handleSensors() { server.send(200, "application/json", sensorsJson()); }

void handleSettings() { server.send(200, "text/html", settingsPage()); }

void handleConnect()
{
  String new_ssid = server.arg("ssid");
  if (new_ssid.isEmpty()) {
    server.send(400, "application/json", "{\"state\":\"failed\",\"reason\":\"empty_ssid\"}");
    return;
  }
  if (wifiSetupState == WS_CONNECTING) {
    server.send(409, "application/json", "{\"state\":\"failed\",\"reason\":\"busy\"}");
    return;
  }
  wifi_ssid = new_ssid;
  wifi_password = server.arg("pass");
  // Trả lời TRƯỚC khi đụng vào Wi-Fi; kết quả thật sẽ được hỏi qua /connect-status.
  server.send(202, "application/json", "{\"state\":\"connecting\"}");
  connectToWiFi();
}

// Bài 4: trình duyệt hỏi vòng mỗi 1 s để biết kết quả kết nối
void handleConnectStatus()
{
  long ap_off_in = 0;
  if (apShutdownPending)
    ap_off_in = ((long)AP_GRACE_MS - (long)(millis() - ap_grace_start_ms) + 999) / 1000;

  String json = "{\"state\":\"";
  json += wifiSetupStateName(wifiSetupState);
  json += "\",\"ssid\":\"";
  json += jsonEscape(wifi_ssid);
  json += "\",\"ip\":\"";
  json += wifiSetupIP;
  json += "\",\"reason\":\"";
  json += wifiFailReason;
  json += "\",\"ap_off_in\":";
  json += String(ap_off_in < 0 ? 0 : ap_off_in);
  json += "}";
  server.send(200, "application/json", json);
}

static const char *failReasonOf(wl_status_t st)
{
  switch (st) {
    case WL_NO_SSID_AVAIL:  return "no_ssid";
    case WL_CONNECT_FAILED: return "auth_failed";
    default:                return "timeout";
  }
}

// ========== WiFi ==========
void setupServer()
{
  server.on("/", HTTP_GET, handleRoot);
  server.on("/toggle", HTTP_GET, handleToggle);
  server.on("/sensors", HTTP_GET, handleSensors);
  server.on("/settings", HTTP_GET, handleSettings);
  server.on("/connect", HTTP_GET, handleConnect);
  server.on("/connect-status", HTTP_GET, handleConnectStatus);   // Bài 4
  server.begin();
}

// Về chế độ chỉ-AP. Gọi khi khởi động, khi nhấn BOOT và khi kết nối thất bại.
// Từ WIFI_AP_STA về WIFI_AP thì AP không bị khởi động lại (cấu hình softAP giữ nguyên),
// nên điện thoại vẫn kết nối và đọc được trạng thái "failed".
void startAP()
{
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid.c_str(), password.c_str()))
    Serial.println("softAP failed (password >= 8?)");    // FIX
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());                       // 192.168.4.1
  isAPMode = true;
  apShutdownPending = false;
  isWifiConnected = false;                               // FIX: internet_task dừng gửi MQTT
}

// Bài 4: thử kết nối router ở WIFI_AP_STA để AP (và điện thoại) KHÔNG bị ngắt.
void connectToWiFi()
{
  bool ap_was_on = (WiFi.getMode() & WIFI_AP) != 0;
  isWifiConnected   = false;              // nếu đang online mạng cũ: internet_task dừng phiên MQTT
  apShutdownPending = false;

  WiFi.mode(WIFI_AP_STA);                 // giữ AP + bật STA
  if (!ap_was_on)                         // đang ở chỉ-STA (sau lần kết nối trước): bật lại AP
    WiFi.softAP(ssid.c_str(), password.c_str());
  if (WiFi.status() == WL_CONNECTED)
    WiFi.disconnect(false, false);        // chỉ ngắt STA khỏi mạng cũ, AP vẫn chạy

  if (wifi_password.isEmpty())
    WiFi.begin(wifi_ssid.c_str());        // mạng mở (không mật khẩu)
  else
    WiFi.begin(wifi_ssid.c_str(), wifi_password.c_str());

  wifiSetupState   = WS_CONNECTING;
  wifiSetupIP      = "";
  wifiFailReason   = "";
  connect_start_ms = millis();
  isAPMode         = false;

  Serial.print("Connecting to: ");
  Serial.println(wifi_ssid);              // FIX: không in mật khẩu, có xuống dòng
  Serial.println("[WIFI] mode AP+STA: AP stays up while connecting");
}

// ========== Main task ==========
void main_server_task(void *pvParameters)
{
  pinMode(BOOT_PIN, INPUT_PULLUP);
  pinMode(LED1_PIN, OUTPUT);                     // FIX
  pinMode(LED2_PIN, OUTPUT);                     // FIX

  startAP();
  setupServer();                                 // FIX: chỉ một lần

  while (1)
  {
    server.handleClient();

    // Nút BOOT -> quay về chế độ AP
    if (digitalRead(BOOT_PIN) == LOW)
    {
      vTaskDelay(pdMS_TO_TICKS(100));            // chống dội
      if (digitalRead(BOOT_PIN) == LOW && !isAPMode)
      {
        startAP();                               // FIX: không gọi lại setupServer()
        wifiSetupState = WS_IDLE;
      }
    }

    // CONNECTING (AP+STA): chờ router tối đa 10 s
    if (wifiSetupState == WS_CONNECTING)
    {
      wl_status_t st = WiFi.status();
      if (st == WL_CONNECTED)
      {
        wifiSetupIP = WiFi.localIP().toString();
        Serial.print("STA IP address: ");
        Serial.println(wifiSetupIP);
        isWifiConnected = true;
        xSemaphoreGive(xBinarySemaphoreInternet); // báo hiệu: Internet sẵn sàng
        wifiSetupState    = WS_CONNECTED;
        apShutdownPending = true;                 // giữ AP thêm để điện thoại đọc IP mới
        ap_grace_start_ms = millis();
        Serial.printf("[WIFI] keeping AP for %lu s so the phone can read the new IP\n",
                      (unsigned long)(AP_GRACE_MS / 1000));
      }
      else if (millis() - connect_start_ms > WIFI_CONNECT_TIMEOUT_MS)
      {
        wifiFailReason = failReasonOf(st);
        Serial.printf("WiFi connect failed (%s)! Back to AP.\n", wifiFailReason);
        startAP();                               // AP_STA -> AP: AP không bị tắt
        wifiSetupState = WS_FAILED;
      }
    }

    // CONNECTED: hết thời gian ân hạn -> tắt AP, chỉ còn WIFI_STA
    if (apShutdownPending && millis() - ap_grace_start_ms >= AP_GRACE_MS)
    {
      apShutdownPending = false;
      WiFi.mode(WIFI_STA);                       // tắt AP, STA vẫn giữ kết nối router
      Serial.println("[WIFI] AP off -> WIFI_STA only");
    }

    vTaskDelay(pdMS_TO_TICKS(20));               // nhường CPU
  }
}
