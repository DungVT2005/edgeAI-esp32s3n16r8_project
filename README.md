# Smart Room Monitoring & Multi-Branch Edge AI System (ESP32-S3 N16R8)

Hệ thống AIoT & Edge AI đa nhiệm chạy trên **ESP32-S3 N16R8** (Dual-core 240 MHz, 16MB QIO Flash, 8MB Octal PSRAM) sử dụng **FreeRTOS 2 Core**, kết hợp **chuỗi bộ lọc tín hiệu số (DSP)** và **3 nhánh mô hình Edge AI (`emlearn` Random Forest)** chạy hoàn toàn độc lập trên vi điều khiển:
1. **Nhánh 1 – Môi trường phòng (DHT22 + LDR + IR):** Dự đoán trạng thái phòng (`comfortable`, `slightly_uncomfortable`, `uncomfortable`).
2. **Nhánh 2 – Sức khỏe sinh học (MAX30102):** Đo Nhịp tim (`BPM`), Oxy máu (`SpO2`), `HRV`, `PI` qua chuỗi lọc 5 tầng + Edge AI phân loại trạng thái (`NGHI NGOI`, `CANG THANG`, `VAN DONG`, `RUNG TAY!`).
3. **Nhánh 3 – Âm thanh & Khẩu lệnh (INMP441 I2S):** Lọc âm thanh 16 kHz (DC Blocker, HPF, LPF, Kalman, Adaptive VAD, Goertzel 4 băng tần) + Edge AI nhận diện khẩu lệnh tiếng Việt ngắn / âm thanh hiển thị trực tiếp lên OLED (`IM LANG`, `BAT DEN`, `TAT DEN`, `DO TIM`, `VO TAY!`).

> **Nguyên tắc vàng Edge AI:** Mọi mô hình AI đều được **huấn luyện trên máy tính (Python + Scikit-learn)** trước, sau đó dùng `emlearn` biên dịch thành mã nguồn C thuần (`room_model.h`, `health_model.h`, `audio_model.h`) nhúng vào ESP32-S3. Khi hoàn thiện, **ESP32-S3 tự suy luận 100% Offline không cần máy tính hay Internet**.

---

## Mục lục
1. [Kiến trúc hệ thống & FreeRTOS 2 Core](#1-kiến-trúc-hệ-thống--freertos-2-core)
2. [Sơ đồ chân đầy đủ cho ESP32-S3 N16R8](#2-sơ-đồ-chân-đầy-đủ-cho-esp32-s3-n16r8)
3. [Chuỗi bộ lọc DSP & 3 Nhánh Edge AI](#3-chuỗi-bộ-lọc-dsp--3-nhánh-edge-ai)
4. [Hướng dẫn sử dụng thiết bị (5 màn hình OLED & Button)](#4-hướng-dẫn-sử-dụng-thiết-bị-5-màn-hình-oled--button)
5. [Hướng dẫn đo cảm biến & Huấn luyện Edge AI (7A & 7B)](#5-hướng-dẫn-đo-cảm-biến--huấn-luyện-edge-ai-7a--7b)
6. [Web Dashboard AIoT & Lưu lịch sử dự đoán](#6-web-dashboard-aiot--lưu-lịch-sử-dự-đoán)
7. [Cấu trúc thư mục dự án](#7-cấu-trúc-thư-mục-dự-án)
8. [Khắc phục lỗi nhanh](#8-khắc-phục-lỗi-nhanh)

---

## 1. Kiến trúc hệ thống & FreeRTOS 2 Core

```text
┌──────────────────────────────────────────────────────────────────────┐
│                         ESP32-S3 N16R8 (240 MHz)                     │
├───────────────────────────────────┬──────────────────────────────────┤
│ CORE 0 (Kết nối mạng)             │ CORE 1 (Thời gian thực, DSP, AI) │
│                                   │                                  │
│ • TaskNetwork (Stack 4096, P1)    │ • TaskMax30102 (100Hz, P3)       │
│   - Wi-Fi & Auto-reconnect MQTT   │   PPG -> DSP 5 tầng -> HealthAI  │
│   - Đọc 3 Queue gửi Broker:       │ • TaskAudio (16kHz I2S, P2)      │
│     1. smartroom/sensors          │   I2S -> HPF/LPF/VAD -> AudioAI  │
│     2. smartroom/prediction       │ • TaskComputeUI (20ms, P2)       │
│     3. smartroom/health           │   DHT22/LDR/IR -> RoomAI         │
│     4. smartroom/audio            │   Button (nhạy tức thì) + OLED   │
└───────────────────────────────────┴──────────────────────────────────┘
          ▲ Đồng bộ an toàn: stateMutex + i2cMutex + 3 Queue ▲
```

- **Tại sao dùng cả biến dùng chung và Queue?**
  - **Biến dùng chung (`sysState`) + `stateMutex`:** lưu trạng thái *mới nhất* để vẽ lên màn hình OLED.
  - **`Queue` (`mqttQueue`, `healthQueue`, `audioQueue`):** truyền dòng gói tin bất đồng bộ từ **Core 1 → Core 0** để gửi MQTT — mất Wi-Fi không bao giờ làm đơ cảm biến, DSP hay nút bấm.
  - **`i2cMutex`:** khóa bus I2C (GPIO 8/9) dùng chung giữa **OLED (`0x3C`)** và **MAX30102 (`0x57`)**.

---

## 2. Sơ đồ chân đầy đủ cho ESP32-S3 N16R8

> **Tất cả linh kiện đều cấp nguồn `3V3` và chung `GND`** để bảo vệ chân GPIO của ESP32-S3 (không chịu được mức logic `5V`).

| STT | Linh kiện | Chân trên linh kiện | ESP32-S3 N16R8 | Giao thức / Chế độ | Ghi chú quan trọng |
| :-: | :--- | :--- | :---: | :--- | :--- |
| 1 | **LDR (Ánh sáng)** | `AO` hoặc `DO` | **GPIO 4** | `ADC1_CH3` | Dùng **ADC1** để không xung đột Wi-Fi. Module 3 chân `DO`: vặn biến trở chỉnh ngưỡng bật/tắt đèn phòng. |
| 2 | **DHT22 (Nhiệt/Ẩm)** | `DATA` | **GPIO 5** | Digital | Nguồn `3V3`. Nếu dùng cảm biến rời 4 chân, thêm trở kéo lên `4.7–10 kΩ` lên `3V3`. |
| 3 | **IR Sensor** | `OUT` | **GPIO 6** | Digital Input | Bắt buộc cấp **`3V3`** (không cấp 5V). Chỉnh biến trở xanh sao cho không có vật thì LED tắt. |
| 4 | **Button (Nút nhấn)** | 1 chân *(chân kia nối `GND`)* | **GPIO 7** | `INPUT_PULLUP` + `RTC_GPIO7` | Nhấn nhanh: đổi màn hình. Giữ **3s** (màn `3/5`): bật/tắt MQTT tức thì. Giữ **5s** (màn khác): Deep Sleep. Giữ **2s**: mở lại máy. |
| 5 | **OLED 0.96" SSD1306** | `SDA` / `SCL` | **GPIO 8 / GPIO 9** | I2C (`0x3C`) | Bus I2C mặc định của ESP32-S3. Dùng chung bus với MAX30102. |
| 6 | **MAX30102 (Tim/SpO2)** | `SDA` / `SCL` | **GPIO 8 / GPIO 9** | I2C (`0x57`) | Nối **chung hàng** `SDA/SCL/3V3/GND` với OLED. Khác địa chỉ nên không trùng. |
| | *(Tùy chọn)* | `INT` | **GPIO 10** | Digital | Không bắt buộc nối. |
| 7 | **INMP441 (Micro I2S)** | `SCK` (BCLK) | **GPIO 11** | I2S Clock | |
| | | `WS` (LRCLK) | **GPIO 12** | I2S Word Select | |
| | | `SD` (DOUT) | **GPIO 13** | I2S Data In | |
| | | `L/R` | **`GND`** | Chọn kênh trái | **Bắt buộc nối `L/R` xuống `GND`** để xuất đúng kênh Left! |
| 8 | **RGB LED Onboard** | WS2812 có sẵn | **GPIO 48** | Neopixel (tích hợp) | Đổi màu tự động theo trạng thái Edge AI (Xanh lá / Vàng / Đỏ / Xanh dương / Tím / Cam). |
| 9 | **LED điều khiển giọng nói** | Chân `+` (qua trở `220–330 Ω`) | **GPIO 14** | Digital Output | Chân `-` nối `GND`. Tự động Bật/Tắt khi Audio AI nhận `"BAT DEN"` / `"TAT DEN"` (≥ 75%). |

### Các chân TUYỆT ĐỐI KHÔNG DÙNG trên ESP32-S3 N16R8
- **GPIO 26 – 32:** Flash nội.
- **GPIO 33 – 37:** **Octal PSRAM 8MB (R8)** — nối vào sẽ treo chip!
- **GPIO 0, 3, 45, 46:** Chân Strapping (chế độ boot).
- **GPIO 19, 20:** Native USB (`D-`, `D+`).
- **GPIO 43, 44:** `UART0` (`TX0`, `RX0` cho nạp code & Serial Monitor).
- *(GPIO 48 đã được sử dụng trực tiếp cho đèn RGB WS2812 onboard báo trạng thái AI).*

---

## 3. Chuỗi bộ lọc DSP & 3 Nhánh Edge AI

Thư viện bộ lọc dùng chung tại `include/SignalFilters.h` gồm đủ 5 bộ lọc chuẩn: **`DcBlocker`**, **`LowPassFilter`**, **`HighPassFilter`**, **`MovingAverageFilter`**, **`KalmanFilter1D`**.

| Nhánh Edge AI | Cảm biến | Chuỗi xử lý DSP | Đầu vào AI (Features) | Nhãn dự đoán trên ESP32-S3 | File model C |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **1. Room AI** *(Đã train)* | DHT22, LDR, IR | Trung bình 10 mẫu ADC | `temperature`, `humidity`, `light_level`, `ir_detected` | `comfortable`, `slightly_uncomfortable`, `uncomfortable` | `include/room_model.h` |
| **2. Health AI** *(7A)* | MAX30102 (100 Hz) | Ngưỡng tay → DC/AC Blocker → LPF 4Hz + MA → Adaptive Peak → Kalman 1D + Warm-up 1.5s & 4 nhịp | `bpm`, `spo2`, `hrv_rmssd`, `perfusion_index`, `peak_stability` | `NGHI NGOI`, `CANG THANG`, `VAN DONG`, `RUNG TAY!` | `include/health_model.h` |
| **3. Audio AI** *(7B)* | INMP441 (16 kHz I2S) | DC Blocker + HPF 100Hz → LPF 4kHz → RMS + MA + Kalman 1D → Adaptive VAD → Goertzel 4 băng tần | `rms_db`, `zcr`, `band_low`, `band_mid_low`, `band_mid_high`, `band_high` | `IM LANG`, `BAT DEN`, `TAT DEN`, `DO TIM`, `VO TAY!` | `include/audio_model.h` |

*(Lưu ý: Trước khi bạn huấn luyện `health_model.h` và `audio_model.h`, firmware tự chạy chế độ phân loại DSP dự phòng nên vẫn hiển thị tốt ngay lập tức; ngay khi bạn chạy script train tạo ra file `.h` và bấm Upload, ESP32-S3 sẽ tự chuyển sang chạy mô hình ML thật!)*

---

## 4. Hướng dẫn sử dụng thiết bị (5 màn hình OLED & Button)

### 4.1. Khởi động
1. Cấp nguồn qua cổng USB-C (`COM/UART` hoặc sạc dự phòng 5V).
2. OLED hiện màn hình chào `SMART ROOM AI / 3-Branch EdgeAI`.
3. ESP32-S3 tự chạy bài **Self-Test 6 mẫu** đối chiếu với Python (in trên Serial Monitor `115200 baud`), đồng thời Core 0 tự kết nối Wi-Fi/MQTT mà không làm chậm Core 1.

### 4.2. 5 màn hình OLED 0.96"
| Màn hình | Nội dung hiển thị | Ý nghĩa |
| :---: | :--- | :--- |
| **1/5 – Main Monitor** | `Temp`, `Hum`, `Light (SANG/TOI)`, `IR (CO/KO)`, kết quả Room AI + `%`, góc phải `[MQTT]`/`[EDGE]` | Giám sát môi trường phòng theo thời gian thực. |
| **2/5 – Edge AI Details** | Nhãn Room AI, Độ tự tin (`%`), Tốc độ suy luận (`us`), Tổng số lần dự đoán | Kiểm tra hiệu năng chạy Edge AI trên ESP32-S3. |
| **3/5 – System & MQTT** | Trạng thái `WiFi`, `MQTT`, chế độ gửi `Send (ON/OFF)`, `Free RAM (KB)` | Theo dõi mạng, RAM trống và bật/tắt chế độ Offline. |
| **4/5 – MAX30102 Health** | `BPM`, `SpO2 (%)`, `HRV (ms)`, `PI (%)` và khung kết quả `AI: NGHI NGOI / RUNG TAY!...` | Đo sức khỏe & phân loại trạng thái sinh lý theo thời gian thực. |
| **5/5 – INMP441 Audio** | Mức âm (`dB`), Nền ồn (`dB`), thanh âm lượng, trạng thái `[ML]`/`[DSP]` và khung `NOI: ...` | Hiển thị độ ồn và khẩu lệnh tiếng Việt / âm thanh vừa nhận diện. |

### 4.3. Thao tác nút nhấn Button (GPIO 7 – Chống dội 2 lớp & Deep Sleep)
*(Nút nhấn đã tích hợp chống dội ≥ 3 mẫu ổn định + 60 ms debounce + 250 ms cooldown sau khi nhả để tránh nhảy đúp màn hình)*

| Thao tác | Đang ở trạng thái / màn hình | Tác dụng |
| :--- | :--- | :--- |
| **Nhấn nhanh (`< 3 giây`)** | Bất kỳ màn hình nào (`1/5 → 5/5`) | Chuyển vòng quanh 5 màn hình: `1/5` → `2/5` → `3/5` → `4/5` → `5/5`. |
| **Nhấn giữ `≥ 3 giây`** | Màn hình `3/5 (System & MQTT)` | **Bật / Tắt MQTT tức thì** (`ON` ↔ `OFF`, gọi `disconnect()` ngay lập tức để chạy thuần Offline Edge AI). |
| **Nhấn giữ `≥ 5 giây`** | Các màn hình còn lại (`1/5`, `2/5`, `4/5`, `5/5`) | **Tắt toàn bộ hệ thống & vào Deep Sleep** (OLED hiện `SYSTEM SLEEP / Tha nut de ngu...` → thả nút ra sẽ tắt OLED, MAX30102, INMP441, LED, Wi-Fi/MQTT). |
| **Nhấn giữ `≥ 2 giây`** | Khi máy đang ở **Deep Sleep** | **Đánh thức & khởi động lại hệ thống** *(nhấn nhả dưới 2 giây máy sẽ tự ngủ tiếp để chống chạm nhầm; tự bỏ qua lần nhả nút mở máy để không nhảy mode)*. |

### 4.4. Đèn RGB Onboard (GPIO 48) & Điều khiển thông minh bằng giọng nói (LED GPIO 14)
- **Đèn RGB Onboard (GPIO 48):**
  - Mặc định (Room AI): Xanh lá = `comfortable` | Vàng = `slightly_uncomfortable` | Đỏ = `uncomfortable`.
  - Màn hình `4/5 HEALTH` (có nhịp ổn định): Xanh dương = `NGHI NGOI` | Tím = `CANG THANG` | Cam = `VAN DONG` | Đỏ = `RUNG TAY!`.
- **Điều khiển thông minh bằng Audio Edge AI (độ tự tin ≥ 75%, chống lặp 1 giây):**
  - **`"BAT DEN"`** *(khi đã train `audio_model.h`)* → Bật LED ngoài ở **GPIO 14** (`HIGH`).
  - **`"TAT DEN"`** *(khi đã train `audio_model.h`)* → Tắt LED ngoài ở **GPIO 14** (`LOW`).
  - **`"DO TIM"`** *(khi đã train `audio_model.h`)* → Tự động nhảy màn hình OLED sang **`4/5 HEALTH`**.
  - **`"VO TAY"`** → Tự động chuyển màn hình OLED sang màn hình kế tiếp.

---

## 5. Hướng dẫn cài đặt từ A–Z, Đo cảm biến & Huấn luyện 3 Nhánh Edge AI

*(Xem danh sách tổng hợp toàn bộ lệnh Terminal tại [COMMANDS.md](COMMANDS.md))*

### 5.0. Cài đặt môi trường từ con số 0 (Chỉ làm 1 lần)
1. **Cài Mosquitto MQTT Broker trên Windows:**
   - Tải tại `mosquitto.org/download/` → cài đặt mặc định vào `C:\Program Files\mosquitto`.
   - Mở `C:\Program Files\mosquitto\mosquitto.conf` bằng **Notepad (Run as administrator)**, thêm 2 dòng sau vào cuối file rồi lưu:
     ```conf
     listener 1883
     allow_anonymous true
     ```
   - Mở `Win + R` → gõ `services.msc` → chuột phải **Mosquitto Broker** chọn **Restart**.
   - Mở **PowerShell (Run as administrator)** mở cổng 1883:
     ```powershell
     New-NetFirewallRule -DisplayName "Mosquitto MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow
     ```
2. **Cài thư viện Python & Tạo file Wi-Fi bí mật (`include/Secrets.h`):**
   ```powershell
   python -m pip install -r AI_Training/requirements.txt
   Copy-Item include/Secrets.example.h include/Secrets.h
   ```
   Mở `include/Secrets.h`, điền tên Wi-Fi **2.4GHz**, mật khẩu Wi-Fi và **IPv4 máy tính** (xem bằng lệnh `ipconfig`).
3. **Nạp firmware lên ESP32-S3:** Cắm cáp USB-C vào cổng `COM/UART`, bấm biểu tượng **Upload (`→`)** ở thanh dưới cùng VS Code.

### 5.1. Thu thập & Huấn luyện Nhánh 1 – Room Edge AI (DHT22 + LDR + IR)
1. **Thu dữ liệu cảm biến phòng** (để chạy nhiều khung giờ / điều kiện nóng-mát-lạnh, xong nhấn `Ctrl + C`):
   ```powershell
   python AI_Training/collector/mqtt_collector.py
   ```
2. **Làm sạch, gán nhãn, huấn luyện, đánh giá & xuất `include/room_model.h`:**
   ```powershell
   python AI_Training/preprocessing/clean_data.py
   python AI_Training/training/train_model.py
   python AI_Training/training/evaluate_model.py
   python AI_Training/training/export_model.py
   ```
3. Bấm **Upload (`→`)** trong VS Code để nạp `room_model.h` mới lên ESP32-S3.

### 5.2. Cách đo MAX30102 chính xác & Huấn luyện Nhánh 2 – Health Edge AI (7A)
1. **Cách đặt ngón tay đúng kỹ thuật:**
   - Bấm nút sang màn hình **`4/5 MAX30102 HEALTH`**.
   - Đặt **nhẹ nhàng** phần thịt đầu ngón trỏ phủ kín mắt LED đỏ của MAX30102 — **không ấn mạnh** (ép dẹt mạch máu mất sóng AC) và **không nhấc hở**.
   - Chờ **~5 giây Warm-up** (hệ thống tự bỏ qua 1.5s đầu + 4 nhịp đầu cho bộ lọc DC/AC & Kalman ổn định; OLED hiện `Dang on dinh bo loc / Nhip: x / 4`). Đủ 4 nhịp mới hiện số thật và gửi MQTT.
2. **Thu dữ liệu có nhãn (~45–60 giây mỗi trạng thái, xong nhấn `Ctrl + C`):**
   ```powershell
   python AI_Training/collector/health_collector.py --label resting_normal
   python AI_Training/collector/health_collector.py --label motion_artifact
   python AI_Training/collector/health_collector.py --label post_exercise
   ```
3. **Huấn luyện & Xuất mô hình C sang ESP32-S3:**
   ```powershell
   python AI_Training/training/train_health_model.py
   ```
   Lệnh này tự tạo `include/health_model.h` và biểu đồ `health_confusion_matrix.png`. Bấm **Upload (`→`)** trong VS Code là ESP32-S3 tự bật **Health Edge AI**!

### 5.3. Cách nói vào INMP441 & Huấn luyện Nhánh 3 – Audio Edge AI (7B)
1. Bấm nút sang màn hình **`5/5 INMP441 AUDIO`**. Nói thử trước micro cách **10–20 cm** để thấy thanh âm lượng và chữ `NOI: ...` phản hồi.
2. **Thu mẫu cho từng khẩu lệnh tiếng Việt (nói rõ lặp lại ~30–40 giây mỗi lệnh, nhấn `Ctrl + C` để đổi lệnh):**
   ```powershell
   python AI_Training/collector/audio_collector.py --label im_lang
   python AI_Training/collector/audio_collector.py --label bat_den
   python AI_Training/collector/audio_collector.py --label tat_den
   python AI_Training/collector/audio_collector.py --label do_tim
   python AI_Training/collector/audio_collector.py --label vo_tay
   ```
3. **Huấn luyện & Xuất mô hình C sang ESP32-S3:**
   ```powershell
   python AI_Training/training/train_audio_model.py
   ```
   Lệnh này tự tạo `include/audio_model.h`. Bấm **Upload (`→`)** trong VS Code → màn hình `5/5` sẽ đổi sang `[ML]` và hiện đúng khẩu lệnh bạn nói (`BAT DEN`, `TAT DEN`, `DO TIM`, `VO TAY!`) trong 1.5 giây!

---

## 6. Web Dashboard AIoT 3 Nhánh & Lưu lịch sử dự đoán
1. Sao chép `include/Secrets.example.h` thành `include/Secrets.h` và điền tên Wi-Fi, mật khẩu, IPv4 máy tính *(file `Secrets.h` đã nằm trong `.gitignore` để không lộ mật khẩu khi đẩy lên GitHub)*.
2. Mở Terminal trong VS Code chạy:
   ```powershell
   python AI_Training/dashboard/app.py
   ```
3. Mở trình duyệt truy cập **`http://localhost:8000`**.
4. Giao diện hiển thị đồng thời **cả 3 nhánh Edge AI**: Môi trường phòng (biểu đồ + thống kê + bảng lịch sử + nút tải CSV), Sức khỏe MAX30102 (`BPM`, `SpO2`, `HRV`, `PI`, `SD`, Health AI), và Âm thanh INMP441 (thanh `dB`, 4 dải tần, `ZCR`, khẩu lệnh Audio AI).

---

## 7. Cấu trúc thư mục dự án

```text
SmartRoomAI/
├── platformio.ini                   # Cấu hình ESP32-S3 N16R8 (16MB QIO, 8MB OPI PSRAM)
├── README.md                        # Tài liệu tổng thể, sơ đồ chân & hướng dẫn sử dụng
├── COMMANDS.md                      # Sổ tay toàn bộ lệnh Terminal theo từng giai đoạn
│
├── include/                         # Header firmware ESP32-S3
│   ├── Config.h                     # Chân GPIO, Wi-Fi, MQTT, chu kỳ đo
│   ├── SignalFilters.h              # Bộ lọc DSP (DC Blocker, LPF, HPF, Moving Avg, Kalman 1D)
│   ├── DhtSensor.h / LdrSensor.h / IrSensor.h
│   ├── Max30102Sensor.h             # Cảm biến nhịp tim & SpO2 (DSP 5 tầng + Warm-up)
│   ├── Inmp441Sensor.h              # Micro I2S 16kHz (DSP + Adaptive VAD + Goertzel 4 băng tần)
│   ├── DisplayManager.h             # Quản lý 5 màn hình OLED SSD1306
│   ├── ButtonManager.h              # Nhấn nhanh & nhấn giữ >= 3 giây
│   ├── MqttManager.h                # Wi-Fi & MQTT (4 topic)
│   ├── AiModel.h / HealthAiModel.h / AudioAiModel.h
│   └── room_model.h                 # (Cùng health_model.h, audio_model.h sau khi train)
│
├── src/                             # Mã nguồn firmware ESP32-S3 (main.cpp FreeRTOS 2 Core)
│
└── AI_Training/                     # Môi trường Python thu thập, huấn luyện & Dashboard
    ├── data/
    │   ├── raw/                     # sensor_data.csv, health_data.csv, audio_data.csv
    │   ├── processed/               # training_data.csv, data_overview.png
    │   └── history/                 # prediction_history.csv
    ├── collector/                   # mqtt_collector.py, health_collector.py, audio_collector.py
    ├── preprocessing/               # clean_data.py
    ├── training/                    # train_model.py, evaluate_model.py, export_model.py,
    │                                # train_health_model.py, train_audio_model.py
    ├── dashboard/                   # app.py (Web Dashboard AIoT)
    ├── models/                      # File .joblib, .h export & ảnh Confusion Matrix
    └── requirements.txt
```

---

## 8. Khắc phục lỗi nhanh
- **OLED không sáng:** Kiểm tra `VCC (3V3)`, `GND`, `SDA (GPIO 8)`, `SCL (GPIO 9)`. Nếu báo không thấy `0x3C`, đổi `OLED_I2C_ADDR` trong `include/Config.h` sang `0x3D`.
- **MAX30102 không lên nhịp / báo rung tay:** Kiểm tra dây `SDA/SCL` chung OLED, nguồn `3V3`, đặt ngón tay **vừa chạm nhẹ** và giữ yên ít nhất 5 giây qua giai đoạn Warm-up.
- **INMP441 luôn hiện `-65 dB` (không có tiếng):** Kiểm tra dây **`L/R` đã nối `GND` chưa** và đúng 3 chân `SCK=11`, `WS=12`, `SD=13`.
- **Không nối được MQTT Broker:** Chạy `ipconfig` xem lại IPv4 máy tính → sửa `MQTT_BROKER` trong **`include/Secrets.h`** → kiểm tra dịch vụ `Mosquitto Broker` (`services.msc`) và Firewall cổng `1883`.
