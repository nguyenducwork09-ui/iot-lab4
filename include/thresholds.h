// Các ngưỡng an toàn dùng trong Bài 2, 3 và 5 — nguồn sự thật DUY NHẤT.
// Muốn đổi ngưỡng thì chỉ sửa ở đây: C++ (Bài 3, 5) dùng trực tiếp, còn đối tượng
// JavaScript T_LIMIT của dashboard (Bài 2) được sinh ra từ chính các hằng số này.
#ifndef __THRESHOLDS_H__
#define __THRESHOLDS_H__

// ---- Nhiệt độ (°C) ----
// Bình thường < 30 <= Chú ý < 35 <= Cảnh báo < 40 <= Nguy hiểm
constexpr float T_CAUTION = 30.0f;
constexpr float T_WARNING = 35.0f;
constexpr float T_DANGER  = 40.0f;
constexpr float T_HYST    = 0.5f;   // trễ khi GIẢM mức (≈ độ chính xác DHT20 ±0.5 °C)

// ---- Độ ẩm (%RH) ----
// Khô < 30 <= Bình thường < 60 <= Ẩm < 70 <= Nguy hiểm
constexpr float H_DRY     = 30.0f;
constexpr float H_HUMID   = 60.0f;
constexpr float H_DANGER  = 70.0f;
constexpr float H_HYST    = 1.0f;   // Bài 3 yêu cầu hysteresis 1 %

#endif
