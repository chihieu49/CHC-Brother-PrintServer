# Brother DCP-7060D — ESP32-S3 Wi-Fi Print & Scan Server

Giải pháp biến máy in đa năng USB **Brother DCP-7060D** thành máy in & máy quét Wi-Fi dùng chung trong mạng LAN thông qua **ESP32-S3 (16MB Flash / 8MB PSRAM)**, kèm ứng dụng Windows giao diện thân thiện song ngữ **Tiếng Việt / English**.

---

## 1. Kết nối phần cứng (Hardware Wiring)

1. Cấp nguồn & kết nối **cổng USB UART (CH343 — COM11)** trên ESP32-S3 vào máy tính để nạp firmware hoặc cấu hình nhanh Wi-Fi.
2. Cắm cáp USB máy in **Brother DCP-7060D** (qua đầu chuyển **USB-C OTG** hoặc cáp USB-A cái nối GPIO19/20) vào **cổng USB Native (OTG)** của ESP32-S3.
   - *Lưu ý:* Trên một số bo mạch ESP32-S3-DevKitC-1, cần hàn nối cầu jumper `USB-OTG` / `5V` (hoặc cấp 5V VBUS) nếu cổng OTG không tự cấp 5V cho USB.

---

## 2. Tính năng chính (Features)

- **Kết nối Wi-Fi linh hoạt:**
  - Cấu hình 1 chạm qua cổng **COM11** ngay trong ứng dụng Windows.
  - Tự phát Wi-Fi cấu hình **`Brother7060D-Setup`** (`192.168.4.1`) khi chưa có Wi-Fi, kèm Captive Portal.
  - Tự động tìm thiết bị trong mạng LAN qua **mDNS (`brother-7060d.local`)** và **UDP Broadcast (port 9101)**.
- **In qua mạng (Network Printing):**
  - Hỗ trợ **TCP RAW Port 9100 (AppSocket / JetDirect)**: in trực tiếp từ Word, Excel, Chrome bằng driver Brother DCP-7060D trên Windows/macOS.
  - **In trực tiếp từ ứng dụng Windows & Web UI** (hỗ trợ **PDF, PNG, JPG, BMP, TXT, PRN**): tích hợp bộ mã hóa **Brother HBP/PJL** (hỗ trợ **In 2 mặt Duplex**, **Eco Mode tiết kiệm mực**, 300/600/1200 DPI).
- **Scan qua mạng (Network Scanning):**
  - Giao tiếp trực tiếp giao thức USB **Brother `brscan4`** trên Interface 1: hỗ trợ **Màu 24-bit**, **Xám (Grayscale)**, **Đen trắng (Text)** ở **150 / 200 / 300 / 600 DPI**.
  - Hỗ trợ ghép nhiều trang thành **PDF**, xuất **PNG / JPG**, xoay ảnh, cắt viền trắng và **Photo (Scan → In trực tiếp)**.
- **Giám sát trạng thái thời gian thực (Live Printer Telemetry):**
  - Hiển thị **Sẵn sàng / Đang in / Đang quét / Chế độ ngủ / Sắp hết mực / Hết mực / Hết giấy / Kẹt giấy / Mở nắp / Lỗi / Mất kết nối USB**.
  - Đọc trực tiếp **% Mực (Toner)**, **% Cụm trống (Drum)**, **Tổng số trang**, và màn hình **LCD máy in** qua USB PJL.

---

## 3. Chạy ứng dụng Windows (Desktop App)

Chạy tệp:
```
Run_Brother_Server_App.bat
```
Hoặc:
```powershell
cd desktop_app
python app.py
```

---

## 4. Lệnh giao tiếp qua cổng COM11 (115200 baud)

- `PING` — Kiểm tra kết nối ESP32-S3
- `STATUS` — Đọc JSON trạng thái máy in & Wi-Fi
- `SCAN_WIFI` — Quét các mạng Wi-Fi xung quanh
- `WIFI:<SSID>|<PASSWORD>|<HOSTNAME>` — Lưu và kết nối Wi-Fi
- `RESET_WIFI` — Xóa Wi-Fi và chuyển về chế độ AP `Brother7060D-Setup`
- `TEST_PAGE` — In trang thử Brother DCP-7060D
- `REBOOT` — Khởi động lại ESP32-S3
