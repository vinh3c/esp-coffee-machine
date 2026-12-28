# ESP32-S3 Super Mini

Template C++ dùng ESP-IDF v5.4.1 và Python 3.11.13 trên Windows, macOS hoặc Linux.
Mặc định dùng flash 4 MB, bảng phân vùng single app và console USB Serial/JTAG.
PSRAM chưa bật. Chương trình ghi log mỗi 5 giây, không cần đấu thêm linh kiện.

## Bắt đầu

Cài Git và uv. Dùng đường dẫn không có khoảng trắng cho dự án và SDK.
Trên Linux, cài thêm trình biên dịch, CMake, Ninja, flex, bison, gperf và
các gói phát triển libffi, OpenSSL, libusb.

Nếu SDK đã có sẵn trong thư mục này, chạy ngay lệnh sau.

```sh
uv run fw build
```

Trên máy mới hoặc khi thiếu công cụ cho S3, chạy `uv run fw bootstrap` một lần.
Để nhiều dự án dùng chung SDK, đặt biến môi trường `ESP_SDK_ROOT` thành
đường dẫn tuyệt đối tới thư mục chứa cả `esp-idf` và `tools` (mặc định là
`.tools/sdk`). Giữ SDK ở vị trí cố định. Mỗi dự án có thư mục build riêng.

## Phát triển

- Viết ứng dụng trong `main/app_main.cpp`. Khai báo file nguồn và thư viện trong `main/CMakeLists.txt`.
- Chỉnh cấu hình cục bộ bằng `uv run fw menuconfig`. Đưa các mặc định dùng chung vào `sdkconfig.defaults`.
- Chạy `uv run fw test` để kiểm tra CLI.
- Firmware nằm trong `build/esp32-s3/native-<platform>-<architecture>/`. CI đóng gói firmware với tên `esp32-s3`.

## Nạp và xem log

Kiểm tra dung lượng flash của bo trước khi nạp. Dùng `uv run fw ports` để tìm cổng.
Thay `COM3` bằng cổng thực tế, ví dụ `/dev/ttyACM0` trên Linux.

```sh
uv run fw dev --port COM3
```

Lệnh này build, nạp firmware và mở monitor ở 115200 baud. Nhấn Ctrl + ] để thoát.
Để chỉ xem log, chạy `uv run fw monitor --port COM3`.
