# ESP32-S3 Super Mini

Template C++ dùng ESP-IDF v5.4.1 và Python 3.11.13 trên Windows, macOS hoặc Linux.
Mặc định dùng flash 4 MB, bảng phân vùng single app và console USB Serial/JTAG.
PSRAM chưa bật.

## Pressure relief valve control

Include `pressure_relief_valve.h` and call `pressure_relief_valve::initialize()` once at startup.
The functions return immediately. The caller decides when to switch.

| Function | GPIO4 | Electrical command |
| --- | --- | --- |
| `pressure_relief_valve::turn_on()` | LOW | Request coil power through the active-low SSR |
| `pressure_relief_valve::turn_off()` | HIGH | Request coil power off |

The firmware has no valve-position feedback. Whether energizing the coil opens the discharge path depends on the valve and its plumbing.

Run `uv run fw test` with a native C++ compiler (GCC, Clang or an MSVC developer shell).
The host tests call the firmware functions with a simulated GPIO driver. They check that
initialization latches GPIO4 HIGH before enabling output, ON drives it LOW, and OFF restores
it to HIGH. Measuring the physical pin and checking the relay are separate bench tests.

## Bench wiring and verification

The controller is an **ESP32-S3 Super Mini** powered through USB. The module is a **single-channel G3MB-202P AC solid-state relay** marked *Low Level Trigger*. The manual GPIO test worked on the bench, with a reported HIGH of about 3.2 V. The user reported connecting 5 V to DC+ and GPIO4 to CH1. Electrical compatibility and load switching still need verification.

| Board or supply | SSR terminal | Setup |
| --- | --- | --- |
| GND | DC− | Control-side common for the proposed non-isolated input connection |
| 5 V supply | DC+ | Confirm the module supply rating before applying 5 V |
| GPIO4 (pad marked 4) | CH1 | Keep disconnected until the input is verified for direct 3.3 V control |
| Machine load circuit | A1 and B1 | Leave both terminals empty for the USB bench test |

1. Disconnect power before changing wires. For the GPIO-only test leave DC+ and CH1 disconnected, then power the ESP32 from USB.
2. Select DC volts. Put the black probe on GND and the red probe on GPIO4. On startup the bench application commands OFF for five seconds, then ON for five seconds, repeating automatically. Expect about 3.3 V for OFF and 0 V for ON.
3. To view the commands, use `uv run fw monitor --port COM7` (substitute the port listed by `uv run fw ports`). The cycle also runs with the monitor closed.
4. Before connecting CH1, confirm the module supply rating and check its input specifications. With the module correctly powered and GPIO4 disconnected, measure CH1 relative to DC−. If CH1 rises to 5 V, use a 3.3 V-compatible driver and check its polarity and reset state before using the valve functions. A single voltage reading does not establish switching thresholds or input current.

An ohms or continuity reading across A1/B1 cannot verify switching of this AC SSR. [Omron SSR test guidance](https://www.ia.omron.com/support/faq/answer/18/faq02058/)

## Connecting to the coffee machine

The five-second loop in `main/app_main.cpp` is a bench test. Replace it with calls from the machine's intended control sequence before connecting the machine. Confirm the required valve state at startup, reset, power loss and the end of brewing.

Before assigning machine wires, obtain the machine wiring diagram, the valve coil label (AC/DC, voltage and current or VA), and the existing switch's terminal markings and function. A1/B1 form the SSR's AC switching path. Check the coil against the relay's load voltage, minimum running current and inductive load rating. A DC coil needs a DC-rated driver. [G3MB relay datasheet](https://omronkft.hu/pdf_en/g3mb.pdf)

Have a qualified technician isolate the machine's electrical supply, let it cool and depressurize it before work. Identify the original switch contacts on the machine schematic and preserve its interlocks and independent pressure protection. Keep machine voltage away from GPIO4, CH1 and the USB circuit. No machine switch terminals or wire colors have been verified for this installation.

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
- Chạy `uv run fw test` để kiểm tra CLI và các hàm điều khiển van.
- Firmware nằm trong `build/esp32-s3/native-<platform>-<architecture>/`. CI đóng gói firmware với tên `esp32-s3`.

## Tải và nạp firmware từ tag

Khi một tag được đẩy lên GitHub, workflow **Native firmware** chạy unit test rồi
build firmware trên Ubuntu từ commit của tag. Build xong, workflow đính kèm
`esp32-s3.zip` vào release của tag đó, và tự tạo release nếu chưa có.

1. Mở **Releases** trên GitHub, chọn đúng tag. Trong mục **Assets**, bấm
   **esp32-s3.zip** để tải. Nếu file chưa có, chờ workflow chạy xong.
2. Giữ nguyên file `esp32-s3.zip`. Với bản thử van, để máy cà phê rời khỏi bo vì
   GPIO4 sẽ tự đổi mức sau khi nạp. Cắm một ESP32-S3 qua USB và đóng monitor đang giữ cổng.
3. Mở terminal trong thư mục tải về. Với Python 3.11 (có `venv` và `pip`) và
   kết nối Internet, chạy một lệnh:

```sh
python esp32-s3.zip
```

Trên macOS/Linux, dùng `python3` nếu đó là tên lệnh Python. File ZIP tự chuẩn bị
`esptool` trong thư mục tạm, tìm cổng USB Serial/JTAG, nạp các file theo
`flasher_args.json` rồi khởi động lại bo. Nếu có nhiều bo, chỉ định cổng của bo cần
nạp, ví dụ `python esp32-s3.zip --port COM7`. Cách này áp dụng cho các
tag có trình nạp Python trong ZIP.

Bản build của branch và pull request không có release. Tải ZIP của chúng trong mục
**Artifacts** của lần chạy tương ứng tại **Actions → Native firmware**.

## Nạp bản build tại máy và xem log

Kiểm tra dung lượng flash của bo trước khi nạp. Dùng `uv run fw ports` để tìm cổng.
Thay `COM3` bằng cổng thực tế, ví dụ `/dev/ttyACM0` trên Linux.

```sh
uv run fw dev --port COM3
```

Lệnh này build, nạp firmware và mở monitor ở 115200 baud. Nhấn Ctrl + ] để thoát.
Để chỉ xem log, chạy `uv run fw monitor --port COM3`.
