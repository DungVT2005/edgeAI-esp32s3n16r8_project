# Sổ Tay Các Lệnh Terminal (Smart Room Edge AI – ESP32-S3 N16R8)

Tài liệu này tổng hợp toàn bộ các lệnh cần gõ trong **Terminal của VS Code** (mở bằng menu **Terminal → New Terminal**) hoặc **PowerShell (Run as Administrator)**, ghi rõ **chạy khi nào** và **để làm gì**.

---

## 1. Cài đặt ban đầu (Chỉ cần chạy 1 lần)

### Cài toàn bộ thư viện Python cho dự án
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Lần đầu thiết lập máy tính (hoặc khi cài lại Python)
- **Để làm gì:** Cài đủ `pandas`, `numpy`, `scikit-learn`, `matplotlib`, `paho-mqtt`, `emlearn`, `joblib` để thu thập dữ liệu, vẽ biểu đồ, huấn luyện và xuất mô hình AI.
```powershell
python -m pip install -r AI_Training/requirements.txt
```

### Tạo file cấu hình Wi-Fi & IP máy tính (`include/Secrets.h`)
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Lần đầu clone dự án từ GitHub về máy mới (chỉ làm 1 lần).
- **Để làm gì:** Tạo file `include/Secrets.h` (đã nằm trong `.gitignore` nên không lộ mật khẩu Wi-Fi) để điền `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER`.
```powershell
Copy-Item include/Secrets.example.h include/Secrets.h
```

### Mở cổng 1883 trên Windows Firewall cho Mosquitto MQTT
- **Chạy ở đâu:** Windows PowerShell mở bằng quyền **Run as administrator**
- **Chạy khi nào:** 1 lần duy nhất sau khi cài Mosquitto MQTT Broker
- **Để làm gì:** Cho phép ESP32-S3 trong cùng mạng Wi-Fi gửi dữ liệu qua cổng `1883` vào máy tính mà không bị tường lửa Windows chặn.
```powershell
New-NetFirewallRule -DisplayName "Mosquitto MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow
```

---

## 2. Lệnh PlatformIO cho ESP32-S3 N16R8

*(Bạn có thể bấm nút ở thanh dưới cùng VS Code, hoặc gõ trực tiếp các lệnh sau trong Terminal VS Code)*

### Biên dịch kiểm tra code (không nạp)
- **Chạy khi nào:** Sau khi sửa code C++ (`include/`, `src/`) muốn kiểm tra xem có lỗi cú pháp không.
- **Để làm gì:** Biên dịch thử firmware ESP32-S3 N16R8 (tương đương bấm dấu tích `✓` ở thanh dưới VS Code).
```powershell
pio run
```

### Biên dịch và nạp code lên ESP32-S3
- **Chạy khi nào:** Sau khi sửa `include/Secrets.h` (đổi Wi-Fi, đổi IP máy tính), sửa `include/Config.h`, hoặc sau khi train xuất mô hình TinyML mới (`room_model.h`, `health_model.h`, `audio_model.h`).
- **Để làm gì:** Nạp chương trình mới nhất vào chip ESP32-S3 (tương đương bấm mũi tên `→` ở thanh dưới VS Code).
```powershell
pio run -t upload
```

### Mở Serial Monitor xem log từ ESP32-S3
- **Chạy khi nào:** Sau khi nạp code xong, muốn xem ESP32-S3 đã kết nối Wi-Fi, kết nối MQTT Broker và đọc cảm biến thành công chưa.
- **Để làm gì:** Hiển thị dòng log trực tiếp từ ESP32-S3. Nhấn `Ctrl + C` để tắt. *(Tương đương bấm biểu tượng phích cắm ở thanh dưới VS Code).*
```powershell
pio device monitor
```

### Nạp code xong mở luôn Serial Monitor (tiện nhất)
- **Chạy khi nào:** Khi muốn nạp code mới và xem ngay kết quả chạy mà không cần bấm 2 lần.
- **Để làm gì:** Upload firmware rồi tự động bật Serial Monitor.
```powershell
pio run -t upload -t monitor
```

### Cập nhật lại IntelliSense khi VS Code báo đỏ giả
- **Chạy khi nào:** Khi vừa đổi cấu hình trong `platformio.ini` hoặc thêm thư viện mới mà VS Code gạch đỏ sai.
- **Để làm gì:** Tạo lại file `compile_commands.json` chuẩn cho ESP32-S3 N16R8.
```powershell
pio run -t compiledb
```

---

## 3. Lệnh chạy theo từng Giai đoạn AI

### Giai đoạn 1 – Thu thập dữ liệu cảm biến từ MQTT vào CSV
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Bất cứ khi nào bạn muốn thu thập dữ liệu mới từ ESP32-S3 (phải để Terminal này **mở liên tục** trong suốt lúc thu thập).
- **Để làm gì:** Lắng nghe topic `smartroom/sensors` từ Mosquitto Broker và tự động ghi từng dòng dữ liệu vào `AI_Training/data/raw/sensor_data.csv`.
- **Cách dừng:** Bấm chuột vào Terminal đang chạy, nhấn **`Ctrl + C`**.
```powershell
python AI_Training/collector/mqtt_collector.py
```

### Giai đoạn 2 – Làm sạch dữ liệu, gán nhãn & vẽ biểu đồ
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Sau mỗi đợt thu thập thêm dữ liệu mới vào `sensor_data.csv` (trước khi huấn luyện AI).
- **Để làm gì:**
  1. Loại bỏ dòng lỗi/thiếu số (`NaN`), dữ liệu ngoài ngưỡng vật lý và dòng trùng thời gian.
  2. Gán nhãn `comfortable`, `slightly_uncomfortable`, `uncomfortable` và xuất ra `AI_Training/data/processed/training_data.csv`.
  3. Vẽ biểu đồ phân tích lưu tại `AI_Training/data/processed/data_overview.png`.
```powershell
python AI_Training/preprocessing/clean_data.py
```

### Giai đoạn 3 – Huấn luyện & đánh giá mô hình Random Forest
- **Chạy khi nào:** Khi `training_data.csv` đã có đủ dữ liệu sạch và đủ 2–3 loại nhãn khác nhau.
- **Để làm gì:** Huấn luyện mô hình Random Forest từ dữ liệu đã gán nhãn, sau đó tính độ chính xác (Accuracy, Precision, Recall, Confusion Matrix).
```powershell
python AI_Training/training/train_model.py
python AI_Training/training/evaluate_model.py
```

### Giai đoạn 4 – Xuất mô hình AI sang mã C cho ESP32-S3
- **Chạy khi nào:** Sau khi đánh giá mô hình ở Giai đoạn 3 đạt yêu cầu.
- **Để làm gì:** Dùng `emlearn` chuyển mô hình Random Forest thành file C header `AI_Training/models/room_model.h` và tự động sao chép vào `include/room_model.h` để nhúng trực tiếp vào firmware ESP32-S3.
```powershell
python AI_Training/training/export_model.py
```

### Giai đoạn 6 – Chạy Web Dashboard AIoT 3 Nhánh & Lưu lịch sử dự đoán
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Khi muốn theo dõi đồng thời cả 3 nhánh Edge AI (Môi trường phòng + Sức khỏe MAX30102 + Âm thanh INMP441), biểu đồ xu hướng và lưu lịch sử dự đoán theo thời gian thực trên trình duyệt.
- **Để làm gì:** Kết nối MQTT Broker lắng nghe 3 topic (`smartroom/prediction`, `smartroom/health`, `smartroom/audio`), tự động lưu lịch sử vào `AI_Training/data/history/prediction_history.csv` và mở Web Dashboard tại `http://localhost:8000`.
- **Cách dừng:** Bấm chuột vào Terminal đang chạy, nhấn **`Ctrl + C`**.
```powershell
python AI_Training/dashboard/app.py
```

### Giai đoạn 7A – Thu thập dữ liệu MAX30102 có nhãn (Nhịp tim, SpO2, HRV, PI, SD)
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Khi đã gắn MAX30102 (I2C GPIO 8/9), muốn thu thập 5 đặc trưng sinh lý đã qua bộ lọc DSP 5 tầng từ topic `smartroom/health` vào `AI_Training/data/raw/health_data.csv` để huấn luyện mô hình Edge AI sức khỏe.
- **Để làm gì:** Lưu từng dòng dữ liệu đã ổn định (đã bỏ qua giai đoạn warm-up 1.5s + 4 nhịp đầu) kèm nhãn trạng thái bạn chọn. Mỗi trạng thái nên đo khoảng 45–60 giây, rồi nhấn **`Ctrl + C`** để đổi sang nhãn khác:
```powershell
# 1. Ngồi thả lỏng nghỉ ngơi bình thường:
python AI_Training/collector/health_collector.py --label resting_normal

# 2. Cố tình rung/lắc nhẹ ngón tay khi đặt lên cảm biến (dạy AI nhận diện nhiễu tay):
python AI_Training/collector/health_collector.py --label motion_artifact

# 3. Vừa vận động nhẹ (nhảy tại chỗ ~30 giây) rồi đặt tay đo:
python AI_Training/collector/health_collector.py --label post_exercise

# 4. Trạng thái căng thẳng / nín thở nhẹ vài giây cho nhịp tăng, HRV giảm (tùy chọn):
python AI_Training/collector/health_collector.py --label stressed_elevated
```

### Giai đoạn 7A – Huấn luyện & Xuất mô hình Edge AI sức khỏe (MAX30102)
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Sau khi đã thu đủ dữ liệu trong `health_data.csv` (tối thiểu ~30–50 mẫu mỗi trạng thái).
- **Để làm gì:** Huấn luyện Random Forest từ 5 đặc trưng MAX30102 (`bpm`, `spo2`, `hrv_rmssd`, `perfusion_index`, `peak_stability`), vẽ `health_confusion_matrix.png`, và tự động xuất `include/health_model.h`. Sau khi chạy xong, bấm **Upload (`→`)** là ESP32-S3 tự bật Health Edge AI thật!
```powershell
python AI_Training/training/train_health_model.py
```

### Giai đoạn 7B – Thu thập dữ liệu âm thanh / khẩu lệnh tiếng Việt (INMP441)
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Khi đã gắn INMP441 (`SCK=11, WS=12, SD=13, L/R=GND`), muốn dạy ESP32-S3 nhận diện khẩu lệnh tiếng Việt hoặc âm thanh phòng.
- **Để làm gì:** Lắng nghe 6 đặc trưng âm thanh đã qua bộ lọc DSP từ topic `smartroom/audio` và lưu vào `AI_Training/data/raw/audio_data.csv`. Nói lặp lại mỗi khẩu lệnh khoảng 30–40 giây rồi nhấn **`Ctrl + C`** để đổi nhãn:
```powershell
python AI_Training/collector/audio_collector.py --label im_lang
python AI_Training/collector/audio_collector.py --label bat_den
python AI_Training/collector/audio_collector.py --label tat_den
python AI_Training/collector/audio_collector.py --label do_tim
python AI_Training/collector/audio_collector.py --label vo_tay
```

### Giai đoạn 7B – Huấn luyện & Xuất mô hình Edge AI âm thanh (INMP441)
- **Chạy ở đâu:** Terminal trong VS Code
- **Chạy khi nào:** Sau khi đã thu đủ dữ liệu các khẩu lệnh/âm thanh trong `audio_data.csv`.
- **Để làm gì:** Huấn luyện Random Forest âm thanh, vẽ `audio_confusion_matrix.png`, và tự động xuất `include/audio_model.h`. Sau khi chạy xong, bấm **Upload (`→`)** là ESP32-S3 tự nhận diện khẩu lệnh Offline và hiện chữ lên màn hình OLED `5/5 AUDIO`!
```powershell
python AI_Training/training/train_audio_model.py
```

---

## 4. Các lệnh kiểm tra nhanh khi gặp lỗi

### Xem địa chỉ IPv4 hiện tại của máy tính
- **Chạy khi nào:** Khi ESP32-S3 báo `[MQTT] Chua ket noi Broker` hoặc `[MQTT] That bai (rc=-2)`.
- **Để làm gì:** Kiểm tra lại dòng **IPv4 Address** trong mục **Wireless LAN adapter Wi-Fi** để điền đúng vào `MQTT_BROKER` trong `include/Secrets.h`.
```powershell
ipconfig
```

### Mở bảng quản lý dịch vụ Windows để khởi động lại Mosquitto
- **Chạy khi nào:** Khi Python báo `Khong ket noi duoc toi Mosquitto Broker` hoặc sau khi vừa sửa file `C:\Program Files\mosquitto\mosquitto.conf`.
- **Để làm gì:** Mở cửa sổ `Services`, tìm dòng **Mosquitto Broker** → chuột phải chọn **Restart** (hoặc **Start**).
```powershell
services.msc
```

### Kiểm tra nhanh số dòng dữ liệu đã thu được trong CSV
- **Chạy khi nào:** Muốn biết nhanh mình đã thu được bao nhiêu mẫu dữ liệu (trừ 1 dòng tiêu đề).
- **Để làm gì:** Đếm tổng số dòng trong file dữ liệu thô và file dữ liệu sạch.
```powershell
(Get-Content AI_Training/data/raw/sensor_data.csv).Count - 1
(Get-Content AI_Training/data/processed/training_data.csv).Count - 1
(Get-Content AI_Training/data/raw/health_data.csv).Count - 1
(Get-Content AI_Training/data/raw/audio_data.csv).Count - 1
```

### Xóa sạch dữ liệu CSV cũ để thu mới từ đầu (tùy chọn)
- **Chạy khi nào:** Khi muốn làm mới hoàn toàn dữ liệu thô của một nhánh trước khi thu lại.
```powershell
# Reset dữ liệu môi trường phòng (Nhánh 1):
Set-Content AI_Training/data/raw/sensor_data.csv "timestamp,temperature,humidity,light_level,ir_detected,label"

# Reset dữ liệu sức khỏe MAX30102 (Nhánh 2):
Set-Content AI_Training/data/raw/health_data.csv "timestamp,bpm,spo2,hrv_rmssd,perfusion_index,peak_stability,label"

# Reset dữ liệu âm thanh INMP441 (Nhánh 3):
Set-Content AI_Training/data/raw/audio_data.csv "timestamp,rms_db,zcr,band_low,band_mid_low,band_mid_high,band_high,label"
```

---

## 5. Lệnh Git đẩy cập nhật lên GitHub
- **Chạy khi nào:** Sau khi bạn train xong model mới (`health_model.h`, `audio_model.h`) hoặc sửa code muốn lưu lên repo GitHub.
```powershell
git add .
git commit -m "Cap nhat du lieu va mo hinh TinyML moi"
git push
```
