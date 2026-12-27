# Bản sửa lỗi "driver không nhận thiết bị" / Driver-not-detected fix

## Windows / app (desktop_app/win_printer_setup.py, app.py)
- Tắt SNMP trên cổng TCP/IP (ESP32 không trả lời SNMP -> Windows báo Offline).
- Tắt bidirectional support cho máy in.
- Không còn tự rơi về driver Generic/Text; báo rõ nếu chưa cài driver Brother.
- Tự xin quyền Administrator (UAC); chạy ở luồng riêng, không đơ giao diện.

## Firmware (nạp lại bằng PlatformIO: pio run -t upload, COM11)
- usb_brother.cpp: timeout USB thật (halt+flush+clear), hết giải phóng transfer đang chạy.
- usb_brother.cpp: mở/đóng thiết bị USB ngoài callback client (tránh deadlock khi đọc Device ID).
- usb_brother.cpp: tự tắt thăm dò PJL sau 3 lần máy in không trả lời.
- net_services.cpp: cổng 9100 không đọc ngược USB khi rảnh (RAW_BACKCHANNEL=0 trong config.h), thêm idle timeout.
