# ESP32-S3 Super Mini

Template C++ dùng ESP-IDF v5.4.1 và Python 3.11.13 trên Windows, macOS hoặc Linux.
Mặc định dùng flash 4 MB, hai vùng app cho OTA và console USB Serial/JTAG.
PSRAM chưa bật.

## Wi-Fi và trang web của máy

1. Nạp firmware này **qua USB một lần**, vì bảng phân vùng đã đổi. Các lần sau dùng OTA.
2. Khi chưa có Wi-Fi, máy phát mạng `CoffeeMachine-XXXX` (bo đã đặt tên khác `coffee`
   thì phát `<tên>-XXXX`). Mật khẩu được tạo ngẫu nhiên
   cho từng bo và in trong log USB, trên dòng `QR text: WIFI:...`.
3. Vào mạng đó. Nếu trang cài đặt không tự mở, vào `http://10.73.42.1/`. Chọn Wi-Fi
   2.4 GHz và nhập mật khẩu. Mạng chỉ được lưu sau khi kết nối thành công. Tại đây có thể
   đặt **mật khẩu trang web**, hoặc để trống nếu không cần.
4. Lưu địa chỉ IP và mật khẩu trang web hiện trên trang, rồi mở `http://coffee.local/`
   từ Wi-Fi nhà. Nếu điện thoại không hỗ trợ mDNS, dùng IP.

Mật khẩu trang web dùng để cập nhật, đổi cài đặt hoặc chạy Function Tests từ mạng nhà, và đổi được trong **Settings**.
Ban đầu nó giống mật khẩu gốc của mạng cài đặt. Đổi nó không làm đổi mật khẩu mạng cài đặt, nên
mã QR vẫn dùng được. Nếu để trống, ai trong mạng nhà cũng nạp được firmware. Trang dùng HTTP không mã hóa, nên chỉ dùng trong mạng tin cậy và không mở cổng ra Internet.

### Tên thiết bị

Mỗi bo có một tên, mặc định là `coffee`, đổi trong **Settings → Tên thiết bị**. Ví dụ bo gắn
máy pha giữ `coffee`, dev board đặt `coffee-dev` và mở ở `http://coffee-dev.local/`. Tên dùng
chữ thường không dấu, số và dấu gạch ngang (không ở đầu hay cuối), tối đa 27 ký tự. Tên lưu
trong NVS của từng bo, giữ qua OTA, khởi động lại và cả khi giữ nút BOOT. Đổi tên không cần
khởi động lại; tên DHCP trên router đổi ở lần xin địa chỉ sau. Nếu đã đổi tên bo, mã QR Wi-Fi
in trước đó không còn đúng tên mạng cài đặt.

Bo từ chối tên mà thiết bị khác đang trả lời. Nếu trùng tên xuất hiện sau, Dashboard báo chung
và Settings ghi chi tiết. Thư viện mDNS có thể tự cho một bo tên `coffee-2`; khi đó trang ghi đúng địa chỉ đang
dùng, và bo tự lấy lại tên đã đặt khi tên đó không còn ai trả lời. Các bo cà phê còn tìm nhau bằng
gói UDP broadcast cổng 32107, nên bo giữ được tên cũng báo trùng. Địa chỉ IP luôn dùng được.

Tạo ảnh QR để dán lên máy (thay nội dung bằng dòng `WIFI:...` trong log):

```sh
uv run --no-project --with segno segno "WIFI:T:WPA;S:CoffeeMachine-XXXX;P:matkhau;;" -o build/wifi-qr.png --scale 8
```

| Tình huống | Máy làm gì |
| --- | --- |
| Mất Wi-Fi | Tự kết nối lại. Sau 5 phút, mở thêm mạng cài đặt và vẫn thử lại mạng cũ |
| Có Wi-Fi trở lại | Tắt mạng cài đặt sau 3 phút |
| Giữ nút **BOOT** 5 giây khi đang chạy | Xóa Wi-Fi đã lưu, đưa mật khẩu trang web về mật khẩu gốc và mở mạng cài đặt |

Đừng giữ BOOT khi cấp điện hoặc reset, vì chip sẽ vào chế độ nạp. Nút RESET chỉ khởi động lại chip.

## Dashboard, Settings và Function Tests

- **Dashboard** (`/#dashboard`): chỉ có thông tin pha cà phê (shot, nhiệt độ, áp suất, gia nhiệt,
  lệnh van và gia nhiệt). Chưa tích hợp cảm biến hoặc điều khiển pha nên hiển thị chưa có dữ liệu,
  không hiển thị số đo giả. Màn hình này hay được chụp để chia sẻ, nên không hiện tên bo, mã bản,
  Wi-Fi, IP hay địa chỉ; cảnh báo chỉ ghi chung và dẫn sang Settings. Tiêu đề tab và tên app
  trên iPhone vẫn là tên bo.
- **Settings** (`/#settings`): Wi-Fi, mật khẩu trang web, version và cập nhật OTA như trước.
  Mục **Hệ thống** có tên và địa chỉ bo, chip, mã bản, mạng, CPU, RAM và flash.
  Khi vào mạng cài đặt hoặc chưa cấu hình Wi-Fi, trang tự mở Settings nếu chưa chọn mục khác.
- **Function Tests** (`/#tests`): kiểm tra từng module khi đấu dây và setup. Hiện có nút
  **Thử van 2 giây** cho van xả áp qua GPIO4 (kích mức thấp) và **Thử SSR 2 giây**
  cho tín hiệu gia nhiệt qua GPIO5 (kích mức cao). Mỗi mục có nút **Dừng / OFF**.
  Trạng thái hiển thị lệnh GPIO; chưa có phản hồi từ tải.
  Bộ hẹn giờ trên ESP32 vẫn chạy khi đóng trang hoặc mất Wi-Fi.
  Dừng vẫn dùng được trong lúc cập nhật. Dùng cùng mật khẩu và quy tắc truy cập như Settings.

### Lịch điều khiển và hạn tắt đầu ra

Firmware hiện điều khiển hai xung thử, van GPIO4 và SSR gia nhiệt GPIO5. Chưa có
lệnh bơm, chu trình pha, hoặc cảm biến. Các chân này áp dụng cho ESP32-S3 trong
repo. Bản dựng thử cho họ chip khác không cấu hình đầu ra hoặc chân BOOT để xóa
Wi-Fi. Target phát hành vẫn là ESP32-S3.

- Với cấu hình ESP-IDF 5.4.1 của repo, FreeRTOS chạy 100 Hz. Task
  `brew_control` chạy mỗi tick (danh nghĩa 10 ms), trên lõi 1 ở ưu tiên 23.
  Task Wi-Fi (23), lwIP (18), HTTP và Wi-Fi manager (5), DNS cổng cài đặt và
  OTA nền (4), mDNS (1), task timer SDK (22) và ngắt ESP Timer dùng lõi 0 theo
  cấu hình mặc định. Ưu tiên 24 dành cho IPC của SDK. Với cấu hình một lõi,
  `brew_control` dùng lõi 0 ở ưu tiên 22 để Wi-Fi vẫn có thể chạy ở 23.
  Nếu đổi lõi Wi-Fi trong menuconfig, kiểm tra cả affinity của lwIP, mDNS và
  timer SDK. Với thư mục build đã có `sdkconfig`, bật
  `CONFIG_ESP_TIMER_SUPPORTS_ISR_DISPATCH_METHOD` và
  `CONFIG_GPIO_CTRL_FUNC_IN_IRAM`, hoặc dựng trong thư mục build mới để áp
  dụng `sdkconfig.defaults`.
- Lệnh Start trả về 202 khi vào ô chờ duy nhất. Task điều khiển nhận lệnh ở
  chu kỳ kế tiếp. Lệnh chưa thực thi sau ba chu kỳ hết hiệu lực. Lệnh trùng
  hoặc lệnh còn lại không kéo dài hay chồng xung đang chạy. Dừng hủy lệnh
  Start đang chờ hoặc yêu cầu OFF ở lần chạy kế tiếp của task.
- GPIO chỉ được bật sau khi đặt thành công timer một lần 2 giây. Ngắt timer
  tắt GPIO bằng mã IRAM. Task điều khiển cũng kiểm tra hạn theo đồng hồ
  đơn điệu tại mỗi chu kỳ. Mã ngắt thực hiện ít thao tác, cùng một vùng
  critical section ngắn với task để bỏ qua ngắt cũ khi một xung mới đã bắt đầu.
  [ESP Timer trong ESP-IDF 5.4.1](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-reference/system/esp_timer.html)
- Đường ghi NVS chặn lệnh Start mới và chờ xung đã nhận kết thúc ở task gọi.
  OTA chỉ bắt đầu khi đầu ra và ô chờ đều trống. Cần giữ quyền ghi flash
  đến hết công việc, gồm cả xác nhận, rollback và thời gian chờ khởi động lại.
  Số liệu flash được đọc trước khi HTTP nhận lệnh. Truy cập flash có thể
  tạm dừng các task trên cả hai lõi. Ngắt IRAM là đường tắt độc lập với HTTP và
  vòng định kỳ, nhưng vẫn có thể trễ khi ngắt bị che. Hạn 2 giây và chu kỳ
  10 ms là thời điểm mục tiêu. Timing cực đại và trạng thái vật lý cần đo
  riêng trên phần cứng.
  [Ràng buộc tác vụ khi truy cập SPI flash](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/spi_flash/spi_flash_concurrency.html)

Tích hợp đọc cảm biến tại điểm được đánh dấu trong `control_task`
(`main/function_tests.cpp`). Lấy mẫu sẵn có cùng timestamp, hoặc tiến một
bước đọc không chặn mỗi chu kỳ. Dành tối đa 1 ms mỗi chu kỳ cho phần này
và xác minh ngân sách với cảm biến thực. Đưa giao dịch bus cần chờ sang task
thu nhận với timeout hữu hạn, rồi đưa mẫu mới nhất về bộ điều khiển.
Khi bổ sung điều khiển pha, kiểm tra tuổi và tính hợp lệ của mẫu trước khi
cấp điện cho đầu ra. Giữ đường tắt theo hạn độc lập với việc thu nhận.

`GET /api/status` trả về `control` với lõi, ưu tiên và các bộ đếm từ lúc boot.
`period_us` là chu kỳ danh nghĩa, `last_interval_us` là khoảng cách giữa
hai lần chạy và `max_jitter_us` là độ lệch tuyệt đối lớn nhất giữa khoảng
cách đó và chu kỳ danh nghĩa. `missed_periods` ước lượng số chu kỳ bị bỏ
qua bằng cách làm tròn khoảng cách theo chu kỳ. `max_work_us` đo phần xử
lý trong mỗi chu kỳ trước khi ghi số liệu. `work_deadline_misses` đếm các
lần xử lý chiếm ít nhất trọn một chu kỳ. `max_cutoff_late_us` đo độ trễ
lớn nhất từ hạn tắt đến lệnh OFF theo hạn. `dropped_starts` đếm lệnh hết
hạn hoặc không đặt được timer.

Khi có quyền chạy trên bo thử, giữ đầu ra OFF và ghi `control` trong một
phút ở chế độ thăm dò thông thường, rồi một phút với nhiều client song song
tải trang và `/api/status`. Ghi chênh lệch bộ đếm missed, các mức cực đại và
cấu hình lõi. Đo độ rộng xung và thời gian Dừng bằng dụng cụ đo GPIO trên bo
thử chỉ khi phép thử tín hiệu GPIO được cho phép, với tải rời khỏi bo.

Trạng thái ON/OFF trong Function Tests là **lệnh điện**. Chỉ thử van khi tải đã sẵn sàng và
máy không pha. Khi thử tín hiệu gia nhiệt, giữ tải điện trở ngắt khỏi SSR. Bơm và cảm biến nhiệt độ, áp suất
chưa được tích hợp hoặc gán GPIO.
Kết nối GPIO4 → CH1 và nguồn 5 V → DC+ đã được người dùng báo lại; GND → DC− vẫn là
đấu nối dự kiến. Chi tiết và các điểm cần xác minh nằm trong phần bench wiring bên dưới.

### Thêm vào màn hình chính iPhone

Trong Safari, mở `http://<tên>.local/` (mặc định `coffee.local`), bấm **Chia sẻ** rồi **Thêm vào MH chính**. Trang mở toàn màn
hình như app. Vì bo dùng HTTP nên không có service worker; thay vào đó trình duyệt lưu sẵn trang trong HTTP cache và
mở ngay. Màn hình chờ hiện đến khi máy trả lời, hoặc tối đa 5 giây nếu máy không trả lời. Vẫn cần cùng mạng với máy. App lưu dữ liệu
riêng với Safari, nên có thể phải nhập lại mật khẩu trang web một lần.
Lúc app khởi động, iOS hiện màn trắng nếu lúc thêm app trang chưa có ảnh khởi động. Trang tự vẽ ảnh màn hình chờ
đúng cỡ màn hình; app đã thêm từ trước phải xóa rồi thêm lại. Bo cũng tắt chế độ ngủ của Wi-Fi để trả lời nhanh hơn.
iPhone giữ icon cũ: muốn thấy icon mới, xóa app rồi thêm lại. Bản SVG ở `assets/icon.svg`:
sửa pixel art trong `scripts/render_icons.py` rồi chạy `uv run python scripts/render_icons.py`.

## Cập nhật qua Wi-Fi

Trang đang mở, kể cả app trên màn hình chính iPhone, tự tải lại khi firmware đổi (lên hoặc xuống bản):
trang mới được tải ngầm trước, tải xong mới reload.
Nếu đang nhập dở, đang thử đầu ra hoặc đang tải file lên thì trang đợi và hiện nút **Tải lại**; trang cũ
không bật được đầu ra, còn lệnh Dừng vẫn dùng được. App đang chạy bản có từ trước tính năng này phải tắt
hẳn và mở lại một lần.

- **Từ GitHub Releases:** mục Settings so version đang chạy với `esp32-s3.bin` của release
  mới nhất và chỉ cài khi bấm nút. File phải tải được **không cần đăng nhập**, nên repo
  private không dùng được cách này. Đổi địa chỉ bằng `CONFIG_DEVICE_FIRMWARE_URL`. Không đặt token vào firmware.
- **Từ file:** mở mục **Cập nhật từ file .bin** trong Settings.
- **Từ máy phát triển:** `uv run fw ota` build rồi nạp tới `coffee.local`. Dùng
  `--host coffee-dev.local` cho bo tên khác, hoặc `--host 192.168.1.50` nếu cần IP. Có thể đặt mật khẩu trang web trong biến `FW_DEVICE_PASSWORD`.

Version lấy từ tag khi CI build, ví dụ `v1.2`. Bản build tại máy là `0.0.0-dev`, nên luôn thấy release là bản mới hơn.
Bản mới được giữ lại khi vào được Wi-Fi hoặc có người mở được trang. Nếu lỗi, khởi động lại trước lúc đó,
hoặc sau 3 phút vẫn không liên lạc được, máy quay về bản cũ. Van nhận lệnh OFF trước khi cài và khi khởi động lại.
Đừng cập nhật khi đang pha.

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
The function-test checks simulate the timer and valve driver to verify the two-second
  timeout, duplicate-start rejection, repeatable Stop, stale callbacks and timer-start failure.
  The heater checks also cover GPIO5 initialization and mutual exclusion between outputs.

For browser checks against a simulated device, run
`uv run --no-project --with playwright python tests/web/check_ui.py` on a machine with
Microsoft Edge installed. This checks desktop/mobile navigation, preserved Settings forms,
output commands, update interlocks and connection loss/recovery without operating hardware.

## Bench wiring and verification

The controller is an **ESP32-S3 Super Mini** powered through USB. The module is a **single-channel G3MB-202P AC solid-state relay** marked *Low Level Trigger*. The manual GPIO test worked on the bench, with a reported HIGH of about 3.2 V. The user reported connecting 5 V to DC+ and GPIO4 to CH1. Electrical compatibility and load switching still need verification.

| Board or supply | SSR terminal | Setup |
| --- | --- | --- |
| GND | DC− | Control-side common for the proposed non-isolated input connection |
| 5 V supply | DC+ | Confirm the module supply rating before applying 5 V |
| GPIO4 (pad marked 4) | CH1 | Keep disconnected until the input is verified for direct 3.3 V control |
| Machine load circuit | A1 and B1 | Leave both terminals empty for the USB bench test |

1. Disconnect power before changing wires. For the GPIO-only test leave DC+ and CH1 disconnected, then power the ESP32 from USB.
2. Select DC volts. Put the black probe on GND and the red probe on GPIO4. The application commands OFF at startup and never switches ON by itself. Expect about 3.3 V. Open **Function Tests**, then press **Thử van 2 giây**: expect about 0 V for two seconds, then about 3.3 V again. **Dừng / OFF** ends the pulse early.
3. To view the commands, use `uv run fw monitor --port COM7` (substitute the port listed by `uv run fw ports`).
4. Before connecting CH1, confirm the module supply rating and check its input specifications. With the module correctly powered and GPIO4 disconnected, measure CH1 relative to DC−. If CH1 rises to 5 V, use a 3.3 V-compatible driver and check its polarity and reset state before using the valve functions. A single voltage reading does not establish switching thresholds or input current.

An ohms or continuity reading across A1/B1 cannot verify switching of this AC SSR. [Omron SSR test guidance](https://www.ia.omron.com/support/faq/answer/18/faq02058/)

## Connecting to the coffee machine

### Thử tín hiệu SSR gia nhiệt nồi hơi

Repo gọi chức năng này là **gia nhiệt**. Tải dự kiến là điện trở gia nhiệt nồi hơi
(*boiler heating element*), tên dùng trong sơ đồ dịch vụ Gaggia Classic 2018. Người dùng
đã xác nhận máy là **Gaggia Classic E24**. Điện áp và sơ đồ đấu dây của máy cụ thể vẫn
cần xác minh. Phép thử GPIO hoạt động độc lập với model máy.
[Sơ đồ dịch vụ Gaggia](https://www.vendingbar.gr/vb2/wp-content/uploads/2025/06/SMA_GAGGIA-CLASSIC-2019_REV03_EN-1.pdf#page=9)
· [Tài liệu Gaggiuino](https://gaggiuino.github.io/)

| Module | GPIO | Trạng thái |
| --- | --- | --- |
| Driver đầu vào cho SSR MGR-1 D4825 | GPIO5 (pad 5), HIGH = ON | Firmware đã gán chân. Chưa xác nhận dây đấu hoặc driver. |

GPIO5 có trên hàng chân của Super Mini thông dụng, hỗ trợ xuất số và còn trống trong
repo trước thay đổi này. GPIO0 dùng cho BOOT, GPIO4 dùng cho van, GPIO19/20 dùng cho USB Serial/JTAG.
GPIO5 tránh các chân strapping, bus flash và chân LED GPIO48 của biến thể thông dụng.
Cần đối chiếu pad 5 và dây đã lắp trên bo thực tế trước khi chốt.
[Pinout Super Mini](https://chiptron.eu/pinouts/esp32-s3-super-mini-pinout/)
· [Bảng GPIO ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-reference/peripherals/gpio.html)

MGR công bố dòng D48 nhận 3–32 V DC ở đầu vào và đóng cắt tải AC. Thông số dòng
điều khiển trên trang hãng là của D4840. Cần thông số riêng của D4825 và kiểm tra
driver trước khi đấu. Chưa xác nhận kích trực tiếp bằng GPIO 3,3 V. Driver cần giữ SSR
OFF khi GPIO thả nổi lúc reset hoặc mất nguồn ESP32, ví dụ bằng điện trở kéo xuống
tại đầu vào logic kích mức cao phù hợp với driver.
[Tài liệu MGR D48](https://mgrssr.com/mgr-1-d48.html)

Để thử firmware, giữ tải điện trở gia nhiệt ngắt khỏi SSR và đo GPIO5 so với GND.
Firmware đặt LOW trước khi bật chế độ đầu ra. **Thử SSR 2 giây** cho tín hiệu HIGH
sau khi hẹn giờ thành công. Hết giờ hoặc bấm **Dừng / OFF** đưa tín hiệu về LOW.
Trạng thái trên web là lệnh GPIO, chưa có phản hồi từ SSR. Trước khi kết nối tải,
cần xác minh sơ đồ, driver, tải, tản nhiệt, cảm biến và các liên động nhiệt hiện hữu,
kể cả bảo vệ quá nhiệt độc lập. Firmware hiện chưa điều khiển nhiệt độ.

Release v1.1 and earlier switch the valve every five seconds as a bench test. Do not connect the machine while one of them is installed, and do not roll back to them. The current application commands OFF at startup and only energizes the valve when a user starts the two-second function test. The machine's control sequence is not implemented yet. Confirm the required valve state at startup, reset, power loss and the end of brewing.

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

### Trang web

Trang viết bằng TypeScript và Preact (cú pháp như React), build bằng Vite. Cần Node.js bản ghi trong `web/.node-version`.
`uv run fw build` tự build trang thành một file HTML duy nhất rồi nhúng vào firmware; bo không chạy Node.

| Thư mục trong `web/src/` | Nội dung |
|---|---|
| `App.tsx` | Bố cục chung, nên đọc đầu tiên |
| `views/` | Ba tab; `views/settings/` có một file cho mỗi khung trong Settings |
| `components/` | Các phần dùng chung: ô nhập, hàng thông tin, biểu đồ |
| `stores/` | Dữ liệu chung: trạng thái máy, tab đang mở, cập nhật trang |
| `api/` | Mọi lệnh gọi tới bo và kiểu dữ liệu trả về |
| `lib/` | Vẽ biểu đồ, ảnh khởi động iPhone, định dạng số |

Sửa giao diện mà không cần nạp firmware: trong `web/`, chạy `npm install` rồi `npm run dev`. Trang gọi bo thật ở
`http://coffee.local` (đổi bằng biến `BOARD`), nên **nút thử van và gia nhiệt chạy thật**.

Chỉ build trang: `uv run fw web`. Test giao diện trên bản vừa build:
`uv run --no-project --with playwright python tests/web/check_ui.py`.

## Tải và nạp firmware từ tag

Khi một tag được đẩy lên GitHub, workflow **Native firmware** chạy unit test rồi
build firmware trên Ubuntu từ commit của tag. Build xong, workflow đính kèm
`esp32-s3.zip` (nạp USB) và `esp32-s3.bin` (OTA) vào release của tag đó, và tự tạo release nếu chưa có.

1. Mở **Releases** trên GitHub, chọn đúng tag. Trong mục **Assets**, bấm
   **esp32-s3.zip** để tải. Nếu file chưa có, chờ workflow chạy xong.
2. Giữ nguyên file `esp32-s3.zip`. Với bản v1.1 trở về trước, để máy cà phê rời khỏi bo vì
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
