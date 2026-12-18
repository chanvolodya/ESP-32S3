# Nhật ký quá trình thực hiện

File này ghi lại **các bước đã làm**, **vì sao làm như vậy**, và **giải thích code**. Mỗi khi xong một bước mới thì bổ sung vào cuối file.

- Kế hoạch tổng thể: [KE_HOACH.md](KE_HOACH.md)
- Hướng dẫn build nhanh: [README.md](README.md)

---

## Bước 1. Lập kế hoạch kiến trúc

**Đã làm:** viết [KE_HOACH.md](KE_HOACH.md) gồm phần cứng, firmware, server và lộ trình.

**Vì sao chọn kiến trúc thiết bị + server (giống XiaoZhi):**

- ESP32-S3 chỉ có 512KB SRAM và 8MB PSRAM. Không đủ để chạy nhận dạng giọng nói tiếng Việt chất lượng tốt (ASR), mô hình ngôn ngữ (LLM) hay tổng hợp giọng nói tự nhiên (TTS).
- Vì vậy thiết bị chỉ làm những việc cần thời gian thực: thu âm, lọc nhiễu, phát hiện giọng nói và wake word, mã hóa/giải mã âm thanh, hiển thị, điều khiển GPIO. Phần AI nặng chạy trên server.
- Lợi ích thêm: đổi model AI, giọng đọc, hay thêm tính năng chỉ cần sửa server, không phải nạp lại firmware.

**Vì sao khuyến nghị fork XiaoZhi thay vì viết từ đầu:** XiaoZhi (giấy phép MIT) đã giải quyết sẵn các phần khó: AEC/VAD/wake word, Opus, OTA, giao thức WebSocket, MCP. Viết lại từ đầu mất 2–3 tháng mới đạt mức tương đương. Fork rồi thay dần từng module thì vừa có sản phẩm chạy sớm, vừa học được cách nó hoạt động.

---

## Bước 2. Chọn sơ đồ chân (pinout)

**Đã làm:** chọn sơ đồ chân **trùng với board `bread-compact-wifi` của XiaoZhi** (chi tiết ở mục 2.2 của KE_HOACH.md).

| Module | Chân → GPIO |
|---|---|
| INMP441 | WS→4, SCK→5, SD→6 |
| MAX98357A | DIN→7, BCLK→15, LRC→16 |
| OLED | SDA→41, SCL→42 |

**Vì sao:**

- **Trùng với XiaoZhi** nên có thể nạp firmware XiaoZhi gốc vào để kiểm tra phần cứng. Khi có lỗi, ta biết ngay lỗi nằm ở phần cứng hay ở code tự viết.
- **Tránh các chân bị chiếm trên bản N16R8:**
  - GPIO26–32 nối với flash và PSRAM bên trong module.
  - GPIO35–37 bị PSRAM octal (8 đường dữ liệu) chiếm thêm. Bản PSRAM quad thì không mất 3 chân này.
  - GPIO0, 3, 45, 46 là chân strapping, quyết định chế độ khởi động. Kéo mức sai lúc bật nguồn thì board không boot.
  - GPIO19/20 là USB, để dành cho việc nạp và debug.
- **Mic và loa dùng hai bộ I2S riêng** (I2S0 thu, I2S1 phát). Như vậy tần số lấy mẫu của mic (16kHz) và của loa (24kHz) độc lập với nhau, không phải resample cả hai về cùng một tần số.

---

## Bước 3. Cấp nguồn cho OLED

**Đã làm:** OLED dùng **3.3V**, nối vào chân 3V3 của ESP32.

**Vì sao không dùng 5V dù module ghi "3.3–5V":**

- Module có ổn áp riêng (IC 662K) nên phần màn hình chịu được 5V.
- Nhưng **điện trở kéo lên của SDA/SCL trên module nối thẳng vào VCC**. Cấp 5V thì đường I2C lên 5V, trong khi GPIO của ESP32-S3 chỉ chịu tối đa khoảng 3.6V. Dùng lâu có thể hỏng chân.
- OLED chỉ tiêu thụ 10–30mA, chân 3V3 của DevKit cấp thoải mái.

---

## Bước 4. Kiểm tra môi trường máy tính

**Đã làm và phát hiện:**

| Kiểm tra | Kết quả | Ý nghĩa / xử lý |
|---|---|---|
| Board USB | `/dev/ttyACM0`, chip **CH343** (`1a86:55d3`) | Board đang cắm vào **cổng UART** (qua chip chuyển USB-Serial), không phải cổng USB native. Log mặc định ra UART0 nên giữ nguyên cấu hình console, không cần sửa. |
| Quyền cổng serial | `/dev/ttyACM0` thuộc nhóm `dialout`, user chưa ở trong nhóm | Chạy `sudo usermod -aG dialout $USER`, có hiệu lực sau khi đăng nhập lại. Tạm thời dùng `sudo chmod a+rw /dev/ttyACM0` (mất quyền khi rút cáp). |
| ESP-IDF | Chưa cài | Tải ESP-IDF **v5.5** vào `~/esp/esp-idf`. |
| Python venv | Thiếu `python3.14-venv` | `install.sh` của ESP-IDF cần tạo virtualenv riêng, nên phải cài gói này bằng `apt`. |
| cmake, ninja | Chưa có | Không cần cài bằng apt, vì `install.sh` tự tải đúng phiên bản ESP-IDF yêu cầu. |

**Vì sao chọn ESP-IDF thay vì Arduino:**

- XiaoZhi và các thư viện âm thanh của Espressif (ESP-SR, esp_audio_codec) đều viết cho ESP-IDF.
- ESP-IDF kiểm soát được bảng phân vùng flash, PSRAM, task FreeRTOS và driver I2S mới. Đây đều là những thứ sẽ cần khi làm phần âm thanh.

**Vì sao chọn v5.5:** đây là bản ổn định, có driver I2C mới (`i2c_master`) và driver SSD1306 trong `esp_lcd`. Bản v6.x đã bỏ hẳn driver I2C cũ, nên code viết theo API mới thì sau này lên v6 không phải sửa nhiều.

**Vì sao clone với `--depth 1 --shallow-submodules`:** chỉ tải commit mới nhất của ESP-IDF và các submodule, không tải toàn bộ lịch sử. Nhờ vậy dung lượng tải giảm từ vài GB xuống còn khoảng vài trăm MB.

---

## Bước 5. Chương trình test OLED: `oled_test/`

**Mục tiêu:** xác nhận dây nối, địa chỉ I2C và màn hình đều hoạt động. Đây là phần nhỏ, dễ kiểm tra nhất, nên làm trước khi đụng tới phần âm thanh phức tạp hơn.

**Vì sao không dùng LVGL ngay:** LVGL mạnh nhưng nặng và nhiều cấu hình. Để kiểm tra phần cứng thì chỉ cần một framebuffer 1KB và một font đơn giản là đủ. Khi màn hình đã chạy chắc chắn, sang giai đoạn giao diện thật (có tiếng Việt có dấu) mới chuyển sang LVGL.

### 5.1 `oled_test/CMakeLists.txt`

```cmake
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(oled_test)
```

Đây là file khai báo project chuẩn của ESP-IDF. Dòng `include` nạp hệ thống build của IDF. Thứ tự bắt buộc là `include` trước rồi mới tới `project()`.

### 5.2 `oled_test/sdkconfig.defaults`

| Dòng | Vì sao |
|---|---|
| `CONFIG_IDF_TARGET="esp32s3"` | Khai báo chip đích. |
| `CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y` | Chữ **N16** trong tên chip là 16MB flash. Mặc định IDF chỉ dùng 2MB, nên phải khai báo để sau này đủ chỗ cho model wake word và 2 phân vùng OTA. |
| `CONFIG_ESPTOOLPY_FLASHMODE_QIO=y` | Đọc flash qua 4 đường dữ liệu, nhanh hơn chế độ DIO mặc định. |
| `CONFIG_SPIRAM=y` + `CONFIG_SPIRAM_MODE_OCT=y` | Chữ **R8** là 8MB PSRAM loại **octal**. Nếu để mặc định (quad) thì PSRAM không khởi tạo được và báo lỗi lúc boot. |
| `CONFIG_SPIRAM_SPEED_80M=y` | Chạy PSRAM ở 80MHz. Bộ đệm âm thanh sau này sẽ nằm trong PSRAM nên cần tốc độ cao. |
| `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240=y` | Chạy CPU ở tốc độ tối đa. Xử lý âm thanh và mã hóa Opus cần nhiều CPU. |
| `CONFIG_FREERTOS_HZ=1000` | Tick 1ms thay vì 10ms mặc định, nên `vTaskDelay(pdMS_TO_TICKS(x))` chính xác tới từng ms. XiaoZhi cũng dùng giá trị này. |

**Vì sao dùng `sdkconfig.defaults` mà không commit file `sdkconfig`:** file `sdkconfig` do IDF tự sinh, dài hàng nghìn dòng và thay đổi theo phiên bản IDF. `sdkconfig.defaults` chỉ ghi những gì ta thực sự muốn đổi, dễ đọc và dễ review hơn.

### 5.3 `oled_test/main/CMakeLists.txt`

```cmake
REQUIRES esp_driver_i2c esp_lcd esp_timer esp_psram
```

Từ IDF 5.3, các driver được tách thành component riêng (ví dụ `esp_driver_i2c`). Khai báo rõ những component nào được dùng thì build nhanh hơn và dễ thấy phụ thuộc. Cụ thể:

- `esp_driver_i2c`: điều khiển bus I2C.
- `esp_lcd`: driver SSD1306.
- `esp_timer`: lấy thời gian để hiển thị uptime.
- `esp_psram`: đọc dung lượng PSRAM để kiểm tra cấu hình.

### 5.4 `oled_test/main/oled.c`: driver màn hình

**a) Khởi tạo bus I2C bằng driver mới `i2c_master`**

```c
i2c_master_bus_config_t bus_cfg = {
    .i2c_port = I2C_NUM_0,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
    ...
};
```

- Dùng `driver/i2c_master.h` thay cho driver cũ `driver/i2c.h`. Driver cũ đã bị đánh dấu lỗi thời và bị xóa ở IDF v6.
- `glitch_ignore_cnt = 7`: bỏ qua các xung nhiễu ngắn trên đường dây. Đây là giá trị Espressif dùng trong ví dụ mẫu.
- `enable_internal_pullup`: bật thêm điện trở kéo lên bên trong chip (khoảng 45kΩ). Module OLED thường đã có pull-up 4.7–10kΩ. Bật thêm thì không hại gì, lại giúp chạy được với module không có pull-up.

**b) Quét bus I2C trước khi khởi tạo**

```c
for (uint8_t a = 0x08; a < 0x78; a++) {
    if (i2c_master_probe(s_bus, a, 50) == ESP_OK) { ... }
}
```

- Lỗi phổ biến nhất khi nối OLED là **đảo dây SDA/SCL** hoặc **module có địa chỉ 0x3D thay vì 0x3C**. Quét toàn bus rồi in ra log giúp chẩn đoán ngay, không phải đoán mò.
- Chỉ quét 0x08–0x77, vì các địa chỉ ngoài khoảng này được chuẩn I2C dành riêng.
- Chương trình **tự chọn** 0x3C hoặc 0x3D, nên không cần sửa code tùy theo module.
- Báo lỗi bằng giá trị trả về chứ không làm chip panic. Nhờ vậy log vẫn hiện rõ nguyên nhân thay vì board khởi động lại liên tục.

**c) Cấu hình panel IO cho SSD1306**

```c
.scl_speed_hz = 400 * 1000,
.control_phase_bytes = 1,
.dc_bit_offset = 6,
```

- **400kHz (Fast-mode I2C):** một khung hình 128×64 là 1024 byte, mỗi byte tốn khoảng 9 xung clock, tức khoảng 23ms một khung. Như vậy đạt tối đa khoảng 40 khung/giây. Nếu chạy 100kHz thì chỉ được khoảng 10 khung/giây, hình động sẽ bị giật.
- **`control_phase_bytes = 1`, `dc_bit_offset = 6`:** khi giao tiếp qua I2C, mỗi lần gửi SSD1306 cần 1 **byte điều khiển** đứng trước. Bit 6 của byte này (bit D/C#) cho biết dữ liệu theo sau là **lệnh** (`0x00`) hay **dữ liệu hiển thị** (`0x40`). Hai thông số này báo cho `esp_lcd` biết để tự chèn byte đó.

**d) Tạo panel SSD1306**

```c
esp_lcd_panel_ssd1306_config_t ssd_cfg = { .height = 64 };
esp_lcd_panel_dev_config_t panel_cfg = {
    .bits_per_pixel = 1,
    .reset_gpio_num = -1,
    .vendor_config = &ssd_cfg,
};
```

- Dùng driver SSD1306 **có sẵn trong ESP-IDF**, không cần thêm thư viện ngoài.
- `height = 64`: SSD1306 có cả loại 128×32. Khai báo rõ để driver cấu hình đúng hệ số multiplex.
- `bits_per_pixel = 1`: màn hình đơn sắc, mỗi pixel chỉ có sáng hoặc tắt.
- `reset_gpio_num = -1`: module 4 chân (VCC, GND, SDA, SCL) không có chân RST.
- Lệnh `esp_lcd_panel_mirror` được để sẵn dưới dạng comment. Một số module lắp kính ngược, khi đó bỏ comment là sửa được.

**e) Framebuffer theo định dạng "page" của SSD1306**

```c
static uint8_t s_fb[128 * 64 / 8];   // 1024 byte
uint8_t *b = &s_fb[(y / 8) * 128 + x];
*b |= (1 << (y % 8));
```

- Bộ nhớ hiển thị (GDDRAM) của SSD1306 chia thành **8 page**, mỗi page cao 8 pixel. **Mỗi byte biểu diễn 8 pixel xếp dọc** (bit 0 ở trên cùng).
- Framebuffer được sắp xếp **giống hệt** cách đó, nên `oled_flush()` chỉ cần gửi nguyên 1024 byte đi, không phải chuyển đổi định dạng. Cách này đơn giản và nhanh.
- Mảng khai báo `static` nên nằm trong vùng nhớ tĩnh, không chiếm stack của task, và chỉ tốn 1KB.
- `oled_pixel` có kiểm tra tọa độ, nên vẽ lệch ra ngoài màn hình cũng không làm hỏng bộ nhớ.

**f) Font 5×7**

- Mỗi ký tự là 5 byte, mỗi byte là **một cột**, bit 0 ở trên cùng. Đây là font kinh điển dùng trên LCD và OLED nhỏ. Cách lưu theo cột cũng trùng với hướng byte của SSD1306.
- Mỗi ô chữ rộng 6 pixel (5 pixel chữ + 1 pixel cách) và cao 8 pixel. Như vậy một dòng chứa được 21 ký tự, màn hình chứa được 8 dòng.
- Tham số `scale` phóng to bằng cách vẽ mỗi pixel thành một ô `scale × scale`. Cách này dùng cho tiêu đề cỡ chữ to mà không cần thêm font thứ hai.
- **Giới hạn:** font chỉ có ASCII (không dấu). Tiếng Việt có dấu sẽ làm bằng LVGL cùng font tự tạo bằng `lv_font_conv` (xem KE_HOACH.md mục 3.3).

**g) Macro `ESP_RETURN_ON_ERROR`**

Macro này lấy từ `esp_check.h`. Nếu một bước khởi tạo lỗi, nó in log kèm tên bước rồi trả mã lỗi ngay, giúp code gọn hơn nhiều so với viết `if (err != ESP_OK) {...}` ở từng dòng.

### 5.5 `oled_test/main/main.c`: chương trình chính

```c
ESP_LOGI(TAG, "... PSRAM: %u KB", esp_psram_get_size() / 1024);
```

Dòng này in dung lượng PSRAM để **xác nhận cấu hình octal PSRAM đúng**. Kết quả phải ra khoảng 8192 KB. Nếu ra 0 hoặc board bị lỗi khi boot thì cấu hình PSRAM sai.

```c
if (err != ESP_OK) { ESP_LOGE(...); return; }
```

Nếu OLED lỗi thì in lý do rồi thoát `app_main`, không reset chip, để bạn đọc được log.

Vòng lặp chính, mỗi 30ms (khoảng 33 khung/giây, dưới giới hạn 40 khung/giây của I2C 400kHz):

| Nội dung vẽ | Vì sao |
|---|---|
| "ESP-AI" cỡ ×2 | Kiểm tra chức năng phóng to chữ. |
| Địa chỉ I2C | Biết module đang dùng 0x3C hay 0x3D. |
| Uptime mm:ss | Số tăng dần chứng tỏ chương trình **không bị treo**. |
| Khung + quả bóng nảy | Kiểm tra vẽ đúng ở mọi vùng của nửa dưới màn hình, không bị lệch page hay sọc. |

Mỗi khung hình vẽ lại **toàn bộ** màn hình (xóa, vẽ, flush). Cách này đơn giản và đủ nhanh. Tối ưu kiểu chỉ cập nhật vùng thay đổi sẽ để LVGL lo ở giai đoạn sau.

---

## Bước 6. Đưa project lên Git

**Đã làm:**

1. `git init`, thêm remote `git@github.com:chanvolodya/ESP-32S3.git`.
2. `git fetch`: repo trên GitHub **đã có sẵn commit "Initial commit"** chứa README.
3. Lấy nhánh `main` từ GitHub về rồi commit tiếp lên trên. **Không dùng force push**, để giữ nguyên lịch sử đã có trên GitHub.
4. Thêm `.gitignore`, bổ sung README, commit rồi push.

**Vì sao `.gitignore` loại các file sau:**

| Loại bỏ | Lý do |
|---|---|
| `build/` | Kết quả biên dịch, nặng hàng trăm MB, luôn tạo lại được. |
| `sdkconfig`, `sdkconfig.old` | Sinh tự động từ `sdkconfig.defaults` (xem 5.2). |
| `managed_components/`, `dependencies.lock` | Thư viện do ESP-IDF Component Manager tự tải về. |
| `.vscode/` | Chứa đường dẫn tuyệt đối riêng của máy (`/home/...`), máy khác dùng sẽ sai. |
| `.env`, `.venv/` | Chuẩn bị cho server Python sau này. `.env` sẽ chứa API key, **không bao giờ được commit**. |

---

## Bước 7. Viết `AGENTS.md` cho AI agent

**Đã làm:** tạo [AGENTS.md](AGENTS.md) và file [CLAUDE.md](CLAUDE.md). File CLAUDE.md chỉ có một dòng `@AGENTS.md`.

**Vì sao:**

- Các AI agent (Claude Code, Codex, Cursor...) mỗi lần làm việc đều bắt đầu mà không nhớ gì về project. `AGENTS.md` cho chúng biết ngay: cách build và nạp, các chân GPIO cấm dùng, quy ước code, và quy tắc phải cập nhật PROCESS.md sau mỗi bước.
- `AGENTS.md` là tên file chuẩn chung mà nhiều công cụ AI tự đọc. Claude Code thì đọc `CLAUDE.md`, nên `CLAUDE.md` chỉ chứa dòng `@AGENTS.md` để nhúng nội dung vào. Như vậy chỉ phải sửa nội dung ở một nơi.
- File viết bằng tiếng Anh vì agent đọc tiếng Anh chính xác hơn. Các tài liệu cho người đọc (README, KE_HOACH, PROCESS) vẫn viết tiếng Việt.
- Những quy tắc quan trọng nhất trong file:
  - Không dùng GPIO26–32 và GPIO35–37.
  - Không chạy `idf.py monitor` trần, vì lệnh này không bao giờ tự thoát và làm agent bị treo.
  - Không tự nạp firmware nếu người dùng chưa yêu cầu.
  - Không force push, không commit API key.
  - Phải nói rõ code đã được kiểm chứng hay chưa.

**Cũng trong bước này:** ESP-IDF v5.5 đã tải xong vào `~/esp/esp-idf`. Vẫn chờ cài `python3.14-venv` để chạy `install.sh`.

---

## Bước 8. Cài ESP-IDF, biên dịch và nạp `oled_test`

**Đã làm:**

1. Cài `python3.14-venv` (người dùng tự chạy bằng sudo), rồi chạy `~/esp/esp-idf/install.sh esp32s3`.
2. Lần build đầu báo lỗi `"cmake" must be available on the PATH`. Nguyên nhân: **trên Linux, `install.sh` không cài cmake và ninja**, vì Espressif giả định máy đã có sẵn từ apt. Cách xử lý: `python tools/idf_tools.py install cmake ninja`, cài bản do ESP-IDF quản lý mà không cần sudo.
3. Build thành công, **không có lỗi hay cảnh báo**. Firmware nặng 257KB, phân vùng app còn trống 75%.
4. Nạp qua `/dev/ttyACM0` thành công.

**Kết quả lần chạy đầu:**

- `esp_psram: Found 8MB PSRAM device` và `PSRAM: 8192 KB`: cấu hình octal PSRAM trong `sdkconfig.defaults` là đúng.
- `Tim thay thiet bi tai 0x3C`, `OLED OK tai dia chi 0x3C`: OLED được nhận và khởi tạo thành công.

---

## Bước 9. Sự cố: bus I2C bị treo (SDA bị giữ ở mức thấp)

**Hiện tượng:** sau vài lần reset board để đọc log:

- Quét I2C thấy các thiết bị **không có thật** ở 0x08 và 0x09.
- Sau đó mọi giao dịch I2C đều báo `probe device timeout` / `I2C transaction timeout`.
- Màn hình không hiện gì.

**Nguyên nhân:**

- Chương trình vẽ lại màn hình khoảng 33 lần mỗi giây, nên **gần như lúc nào cũng đang gửi dữ liệu qua I2C**.
- Khi ESP32 bị reset (qua chân EN, do mở cổng serial hoặc do lệnh flash), **OLED không bị reset theo**, vì nó vẫn có điện từ 3V3.
- OLED đang nhận dở một byte nên kẹt lại và **giữ SDA ở mức thấp**.
- Khi SDA bị kéo thấp, mọi địa chỉ khi quét đều trông như có thiết bị trả lời ACK. Đó là lý do xuất hiện địa chỉ ảo 0x08/0x09, và các giao dịch sau đó đều treo.

**Xử lý trong code** (hàm `i2c_bus_recover()` trong [oled_test/main/oled.c](oled_test/main/oled.c)): trước khi tạo bus I2C, chương trình tự điều khiển hai chân SDA/SCL như GPIO thường:

1. Đặt cả hai chân ở chế độ **open-drain** có pull-up. Đây là kiểu chân giống I2C thật: chỉ kéo xuống thấp, không bao giờ đẩy lên cao. Như vậy không bao giờ đối đầu với OLED đang kéo SDA xuống.
2. Nếu đọc thấy SDA ở mức thấp, phát **tối đa 9 xung trên SCL**. Một byte I2C gồm 8 bit cộng 1 bit ACK, nên 9 xung đủ để OLED gửi nốt phần còn dở và nhả SDA. Đây là cách "bus clear" chuẩn trong đặc tả I2C (NXP UM10204, mục 3.1.16).
3. Tạo điều kiện **STOP** (SDA đi từ thấp lên cao trong lúc SCL đang cao) để OLED quay về trạng thái chờ.
4. `gpio_reset_pin()` trả hai chân về trạng thái mặc định, để driver `i2c_master` cấu hình lại.

Phần này cần thêm `esp_driver_gpio` vào `REQUIRES`, và dùng `esp_rom_delay_us()` để tạo độ trễ cỡ micro giây (`vTaskDelay` chỉ chia nhỏ được tới mức 1ms).

**Kết quả:** lần này OLED đã kẹt quá sâu, 9 xung vẫn không gỡ được. Log báo `Khong giai phong duoc SDA`. Phải **rút cáp USB khoảng 5 giây** để ngắt điện cả OLED. Sau khi cắm lại:

- Quét I2C chỉ còn đúng 0x3C, OLED OK.
- Người dùng xác nhận màn hình hiện chữ và hình động.
- **15 giây theo dõi: 0 lỗi, 0 lần reset.**

Hàm recovery vẫn được giữ lại. Nó xử lý được các trường hợp kẹt nhẹ (thường gặp), còn trường hợp kẹt nặng thì in log hướng dẫn ngắt điện.

**Cách tránh gây lại lỗi:** đọc log mà **không reset board**, bằng [scripts/serial_log.py](scripts/serial_log.py). Script thả DTR/RTS trước khi mở cổng. Trên thực tế, lần mở cổng đầu tiên sau khi cắm cáp vẫn reset board một lần, do driver CDC-ACM của Linux; các lần mở sau thì không reset nữa.

**Hướng xử lý triệt để về sau** (khi làm PCB): cấp nguồn OLED qua một chân GPIO hoặc transistor để ESP32 tự tắt/bật nguồn OLED khi khởi động, hoặc chọn module OLED có chân RST và nối chân đó vào GPIO.

---

## Bước 10. Quyền cổng serial: `sg dialout`

**Hiện tượng:** người dùng đã chạy `usermod -aG dialout`, nhưng phiên đăng nhập hiện tại chưa nhận nhóm mới. Lệnh `chmod a+rw /dev/ttyACM0` thì mất tác dụng mỗi lần cắm lại cáp, vì udev tạo lại file thiết bị với quyền mặc định.

**Cách xử lý không cần sudo, không cần đăng nhập lại:**

```bash
sg dialout -c ".venv/bin/python scripts/serial_log.py -t 10"
sg dialout -c "idf.py -p /dev/ttyACM0 flash"
```

Lệnh `sg` chạy một lệnh với quyền của một nhóm mà tài khoản **đã là thành viên** (theo `/etc/group`), kể cả khi phiên hiện tại chưa nhận nhóm đó. Sau khi đăng xuất và đăng nhập lại một lần thì không cần `sg` nữa.

---

## Bước 11. Requirements và script cài đặt cho máy mới

**Đã làm:**

- [requirements.txt](requirements.txt): thư viện Python của project. `pyserial` dùng để đọc log, `cairosvg` dùng để xuất sơ đồ PNG. Không liệt kê thư viện của ESP-IDF, vì ESP-IDF tự quản lý trong `~/.espressif/python_env/`. Ghi trùng ở đây dễ gây xung đột phiên bản.
- [scripts/setup.sh](scripts/setup.sh): kiểm tra 6 mục (gói apt, nhóm dialout, ESP-IDF v5.5, toolchain + cmake/ninja, `.venv`, board). Thiếu mục nào thì cài mục đó. Tùy chọn `--check` chỉ kiểm tra, trả mã thoát 1 nếu thiếu.
- [scripts/serial_log.py](scripts/serial_log.py): đọc log không reset (xem bước 9).
- [docs/wiring.svg](docs/wiring.svg) / [docs/wiring.png](docs/wiring.png): sơ đồ nối dây. Bản SVG là bản gốc sửa được; bản PNG xuất ra bằng cairosvg để xem nhanh và nhúng vào README.

**Vì sao script viết như vậy:**

- **Chạy lại nhiều lần không sao:** mỗi bước kiểm tra trước, đã có thì bỏ qua. Chạy lại an toàn.
- **Kiểm tra venv bằng cách chạy thử** `import ensurepip`, chứ không kiểm tra tên gói `python3-venv`. Lý do: Ubuntu chia thành `python3.X-venv` theo từng phiên bản Python. Trên máy này `python3-venv` không được cài, nhưng `python3.14-venv` có, và venv vẫn hoạt động.
- **Phân biệt "chưa ở trong nhóm dialout" với "đã ở trong nhóm nhưng phiên chưa nhận":** dùng `id -nG` (phiên hiện tại) so với `id -nG $USER` (theo `/etc/group`).
- **Cài cmake/ninja qua `idf_tools.py`** để luôn đúng phiên bản ESP-IDF yêu cầu (xem bước 8).

---

## Bước 12. Tách driver OLED thành component dùng chung + viết `audio_test` (test mic)

**Đã làm:**

- Chuyển `oled.c`/`oled.h` từ `oled_test/main/` sang [components/oled/](components/oled/). Mỗi project khai báo `set(EXTRA_COMPONENT_DIRS ../components)` trong `CMakeLists.txt` và thêm `REQUIRES oled`.
  - **Vì sao:** project nào cũng cần màn hình (oled_test, audio_test, firmware chính sau này). Nếu copy file sang từng project thì sửa một lỗi (như hàm bus recovery ở bước 9) phải sửa ở nhiều chỗ. Dùng `git mv` để giữ được lịch sử của file.
- Tạo [audio_test/](audio_test/), dùng chung `sdkconfig.defaults` với oled_test (cấu hình N16R8).
- Đã build lại `oled_test` sau khi tách: vẫn thành công.

### Giải thích code `audio_test/main/mic.c`

| Cấu hình | Vì sao |
|---|---|
| `I2S_NUM_0`, `I2S_ROLE_MASTER` | ESP32 tạo xung BCLK và WS cho mic. INMP441 chỉ chạy được ở chế độ slave. Dùng I2S0 cho mic để dành I2S1 cho loa (KE_HOACH.md 2.2). |
| `dma_desc_num = 6`, `dma_frame_num = 240` | 6 buffer × 15ms = 90ms đệm. Trong lúc CPU bận gửi một khung hình lên OLED (khoảng 23ms), DMA vẫn tiếp tục nhận âm thanh nên không bị mất mẫu. |
| `I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(32BIT, MONO)` | INMP441 xuất theo chuẩn Philips I2S: dữ liệu 24-bit, căn theo bit cao, nằm trong khung 32-bit. Phải đọc 32-bit, nếu đọc 16-bit sẽ mất dữ liệu. |
| `slot_mask = I2S_STD_SLOT_LEFT` | Chân L/R của mic nối GND nên mic chỉ gửi ở nửa khung WS = 0, tức kênh trái. Đọc nhầm kênh thì sẽ nhận toàn số 0. |
| `mclk = I2S_GPIO_UNUSED` | INMP441 không cần master clock, nên tiết kiệm được một chân. |

### Giải thích code `audio_test/main/main.c`

- **`raw >> 8`:** bỏ 8 bit thấp vô nghĩa, lấy mẫu 24-bit có dấu. Dùng dịch phải số học nên giữ đúng dấu.
- **Lọc DC** `dc += (s - dc) / 4096`: INMP441 có một độ lệch DC nhỏ. Nếu không trừ đi, RMS sẽ luôn cao giả tạo, kể cả khi phòng hoàn toàn im lặng. Đây là bộ lọc thông thấp một cực, với hằng số thời gian 4096 mẫu ≈ 0.26 giây. Lấy tín hiệu trừ đi đầu ra của nó thì được bộ lọc thông cao.
- **dBFS → dB SPL:**
  - dBFS = 20·log10(RMS / 2²³), trong đó 2²³ là biên độ tối đa của mẫu 24-bit.
  - Datasheet INMP441 ghi độ nhạy **−26 dBFS tại 94 dB SPL**, nên SPL ≈ dBFS + 120.
  - Đây là ước lượng: chưa hiệu chuẩn, chưa áp trọng số A.
- **Phát hiện "NO DATA":** khối mẫu toàn số 0, hoặc min = max (giá trị không đổi khi dây SD bị hở). Khi đó màn hình gợi ý kiểm tra dây, không hiển thị số dB vô nghĩa.
- **Khối 512 mẫu (32ms):** đủ ngắn để thanh VU phản ứng nhanh, đủ dài để giá trị RMS ổn định.
- **Chỉ vẽ OLED mỗi 2 khối** (khoảng 15 khung/giây): giảm thời gian bận bus I2C, và giảm khả năng reset trúng lúc đang truyền (bước 9).
- **Vạch peak hold** giảm 0.5 dB mỗi khối (khoảng 15 dB/giây), giống đồng hồ VU thật, giúp nhìn thấy các tiếng ngắn như vỗ tay.

**Trạng thái:** build thành công, **chưa nạp và chưa test trên phần cứng**. Lúc định nạp thì board đã bị rút khỏi máy.

---

## Trạng thái hiện tại

- [x] Kế hoạch tổng thể
- [x] Code `oled_test`
- [x] Đưa lên GitHub (lần 1)
- [x] `AGENTS.md` cho AI agent
- [x] Cài ESP-IDF v5.5 + toolchain esp32s3
- [x] Biên dịch và nạp `oled_test`: **OLED hoạt động, đã kiểm chứng trên phần cứng**
- [x] Sơ đồ nối dây `docs/wiring.png`
- [x] `requirements.txt` + `scripts/setup.sh`
- [x] Code `audio_test` (VU meter cho mic), build thành công
- [ ] Nạp `audio_test` và kiểm chứng mic INMP441 trên phần cứng
- [ ] Test loa MAX98357A (thu âm rồi phát lại)
