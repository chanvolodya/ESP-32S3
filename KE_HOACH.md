# Kế hoạch xây dựng trợ lý giọng nói AI trên ESP32-S3-N16R8 (kiểu XiaoZhi, tự custom)

**Phần cứng chính:** ESP32-S3-N16R8 · mic INMP441 · OLED 0.96" SSD1306 · ampli MAX98357A

**Ý tưởng chính:** ESP32 chỉ làm phần thu âm, phát âm, hiển thị và điều khiển thiết bị. Phần nặng là nhận dạng giọng nói (ASR), mô hình ngôn ngữ (LLM) và tổng hợp giọng nói (TTS) chạy trên server riêng. XiaoZhi cũng chia việc như vậy.

---

## 1. Kiến trúc tổng thể

```
┌──────────────── Thiết bị ESP32-S3 ─────────────────┐        ┌──────────── Server (PC/VPS/Docker) ────────────┐
│ INMP441 ─I2S RX─► AFE (lọc nhiễu, VAD, wake word)  │        │  WebSocket gateway                              │
│                   └► mã hóa Opus 16kHz ──────────────────────►  ├► VAD (Silero)                              │
│                                                    │  WS    │  ├► ASR tiếng Việt (Whisper / FPT / Google)    │
│ MAX98357A ◄I2S TX─ giải mã Opus ◄────────────────────────────  ├► LLM + gọi công cụ (Claude ...)             │
│ OLED ◄─ trạng thái, phụ đề, biểu cảm               │  JSON  │  ├► TTS (Edge-TTS / FPT / Google)              │
│ GPIO/relay/cảm biến ◄─ lệnh IoT (MCP tools) ◄────────────────  └► bộ nhớ hội thoại, Home Assistant, OTA       │
└────────────────────────────────────────────────────┘        └────────────────────────────────────────────────┘
```

---

## 2. Phần cứng

### 2.1 Danh sách linh kiện (BOM)

| Linh kiện | Ghi chú |
|---|---|
| ESP32-S3-N16R8 DevKitC-1 | 16MB flash, 8MB PSRAM loại octal. Đủ chỗ chạy wake word và giữ bộ đệm âm thanh. |
| INMP441 | Mic I2S số, 24-bit. |
| MAX98357A | Ampli class-D I2S, khoảng 3W. |
| Loa 4Ω 3W hoặc 8Ω 2W, đường kính 28–40mm | Nên chọn loa có hộp cộng hưởng. |
| OLED 0.96" SSD1306 I2C 128x64 | Nếu mua bản SPI thì cần đổi lại sơ đồ chân. |
| 1–3 nút nhấn | Gồm nút Talk/Boot và nút âm lượng (tùy chọn). |
| Pin (tùy chọn) | Li-ion 18650 hoặc LiPo, mạch sạc IP5306 hoặc TP4056, LDO 3.3V dòng thấp (ME6211/AP2112). |
| Tụ lọc | 100nF cho mỗi IC, thêm 10–100µF ở chân VIN của ampli. |

### 2.2 Sơ đồ nối chân

Sơ đồ này **trùng với board `bread-compact-wifi` của XiaoZhi**. Nhờ vậy có thể nạp firmware XiaoZhi gốc vào để test phần cứng ngay.

| Module | Chân module | GPIO ESP32-S3 |
|---|---|---|
| **INMP441** | VDD / GND | 3V3 / GND |
| | WS | **GPIO4** |
| | SCK | **GPIO5** |
| | SD | **GPIO6** |
| | L/R | GND (chọn kênh trái) |
| **MAX98357A** | VIN / GND | **5V** (to hơn so với 3.3V) / GND |
| | DIN | **GPIO7** |
| | BCLK | **GPIO15** |
| | LRC | **GPIO16** |
| | SD | Nối VIN, hoặc nối 1 GPIO nếu muốn tắt loa khi không phát (giảm tiếng xì) |
| | GAIN | Để trống (9dB). Nối GND thì được 12dB. |
| **OLED** | SDA / SCL | **GPIO41 / GPIO42** |
| Nút Boot/Talk | | GPIO0 |
| Nút cảm ứng/Talk phụ | | GPIO47 |
| Volume + / − | | GPIO40 / GPIO39 |
| LED RGB onboard | | GPIO48 |

**Lưu ý riêng cho bản N16R8:**

- **Không dùng GPIO26–32** vì đã nối với flash và PSRAM. **Không dùng GPIO35–37** vì PSRAM octal chiếm.
- GPIO0, 3, 45, 46 là chân strapping, không nên kéo mức lúc khởi động.
- GPIO19/20 là USB-JTAG/CDC, nên để dành cho việc nạp và debug.

### 2.3 Lưu ý thiết kế phần cứng

1. **Tách mic xa loa và cách âm cho mic.** Cho mic hướng ra ngoài vỏ qua một lỗ nhỏ, có đệm cao su. Đây là nguyên nhân số 1 gây tiếng vọng và tự kích hoạt.
2. **Nguồn:** khi phát to, MAX98357 kéo dòng đỉnh khoảng 1A. Cần tụ 100–470µF ở VIN và đi dây GND hình sao. Nếu dùng pin, phải có mạch boost 5V đủ dòng.
3. Dây I2S nên ngắn (<10cm). Nếu dây dài, thêm điện trở 22–33Ω nối tiếp ở BCLK.
4. **Giai đoạn sau:** tự vẽ PCB bằng KiCad. Có thể dùng module ESP32-S3-WROOM-1-N16R8 hàn trực tiếp, cộng mạch sạc, mic, ampli trên cùng một board. Sau đó in 3D vỏ.

---

## 3. Phần mềm thiết bị (firmware)

### 3.1 Chọn hướng làm (khuyến nghị: fork XiaoZhi rồi custom dần)

| Hướng | Ưu | Nhược |
|---|---|---|
| **A. Fork `xiaozhi-esp32`** (giấy phép MIT, ESP-IDF, C++) | Đã có sẵn AEC/VAD/wake word, Opus, OTA, LVGL, MCP, tiếng Việt. Chạy được sau vài ngày. | Code lớn, mất thời gian đọc hiểu. |
| B. Tự viết từ đầu trên ESP-IDF | Hiểu và kiểm soát toàn bộ | Mất 2–3 tháng mới bằng được mức A |

Đi hướng A trước, sau đó thay dần các module bằng code riêng: giao thức, giao diện, IoT.

### 3.2 Nền tảng

- **ESP-IDF v5.4+** và FreeRTOS.
- **ESP-SR (AFE):** lọc nhiễu, VAD, WakeNet. Wake word có sẵn là "Hi ESP", "Hi Lexin"... Nếu muốn wake word riêng (ví dụ "Ê Bông ơi"), có hai cách: đặt Espressif train (có phí), hoặc dùng **microWakeWord** (TFLite Micro, train miễn phí).
- **esp-opus / esp_audio_codec:** mã hóa và giải mã Opus.
- **LVGL 9 + esp_lcd SSD1306** cho màn hình.
- **esp_websocket_client**, có thể thêm MQTT+UDP nếu cần độ trễ thấp hơn.

### 3.3 Các module và task FreeRTOS

| Module | Nhiệm vụ |
|---|---|
| `audio_input` | Dùng I2S0 RX, 16kHz, mẫu 32-bit, dịch xuống 16-bit. Đưa qua AFE (lọc nhiễu, AGC, VAD, wake word), rồi mã hóa Opus khung 60ms. |
| `audio_output` | Nhận Opus 24kHz từ server, giải mã, resample, ghi ra I2S1 TX. Có ring buffer trong PSRAM. |
| `protocol` | WebSocket. Gói JSON cho điều khiển, gói binary cho Opus. |
| `state_machine` | `Idle → Listening → Thinking → Speaking → Idle`. Hỗ trợ **ngắt lời** (barge-in): đang phát mà nhấn nút hoặc gọi wake word thì dừng TTS. |
| `display` | Hiển thị Wi-Fi, pin, trạng thái, phụ đề chạy chữ, biểu cảm. Font tiếng Việt tạo bằng `lv_font_conv`, cỡ 12–14px, dải U+0020–007F, U+00C0–01B0, U+1EA0–1EF9. |
| `wifi_provision` | Phát SoftAP kèm captive portal để nhập Wi-Fi, lưu vào NVS. |
| `iot / mcp` | Thiết bị khai báo các "tool": `set_relay`, `get_temperature`, `set_volume`... Server cho LLM gọi các tool này. |
| `ota` | `esp_https_ota`, kiểm tra phiên bản mới mỗi lần khởi động. |

### 3.4 Giao thức thiết bị ↔ server

Giống XiaoZhi để dùng lại được server có sẵn:

```json
→ {"type":"hello","version":1,"audio_params":{"format":"opus","sample_rate":16000,"frame_duration":60}}
→ {"type":"listen","state":"start","mode":"auto"}      + các khung Opus binary
← {"type":"stt","text":"bật đèn phòng khách"}
← {"type":"llm","emotion":"happy"}
← {"type":"tts","state":"sentence_start","text":"Đã bật đèn rồi nhé"} + Opus binary
← {"type":"mcp","payload":{"method":"tools/call","params":{"name":"set_relay","arguments":{"ch":1,"on":true}}}}
```

### 3.5 Bảng phân vùng flash 16MB (gợi ý)

```
nvs       16K | otadata 8K | phy_init 4K
model     2M    (mô hình ESP-SR: WakeNet/MultiNet)
ota_0     4M
ota_1     4M
assets    ~5.9M (font, ảnh biểu cảm, âm thanh thông báo)
```

---

## 4. Phần mềm server (backend)

### 4.1 Hai lựa chọn

1. **Dùng ngay `xiaozhi-esp32-server`** (Python, mã nguồn mở, chạy bằng Docker). Có giao diện quản lý, cắm được nhiều loại ASR/LLM/TTS. Đây là cách nhanh nhất để có hệ thống chạy.
2. **Tự viết server Python** (FastAPI + websockets) theo pipeline dưới đây. Cách này dễ custom sâu hơn.

### 4.2 Pipeline (stream theo câu để giảm độ trễ)

```
Opus → giải mã PCM → VAD (Silero) phát hiện hết câu
     → ASR tiếng Việt: faster-whisper large-v3-turbo (tự host, cần GPU) | FPT.AI / Viettel AI / Google STT (cloud)
     → LLM (stream) + tools (MCP của thiết bị, Home Assistant, thời tiết, nhắc việc...)
     → tách câu theo dấu . ! ? → TTS từng câu: Edge-TTS vi-VN-HoaiMyNeural (miễn phí) | FPT.AI | Google
     → mã hóa Opus 24kHz → gửi về thiết bị
```

**LLM:** dùng Claude qua SDK Python `anthropic`.

- Model mặc định: `claude-opus-5-5`, đặt `effort: "low"` cho hội thoại để phản hồi nhanh, và stream output.
- Nếu muốn ưu tiên tốc độ hoặc chi phí, có thể đổi sang `claude-haiku-5-5` hoặc `claude-sonnet-5-5`.
- Khai báo các tool (`set_relay`, `get_temperature`, ...) để model điều khiển thiết bị.
- System prompt đặt tính cách cho trợ lý và yêu cầu trả lời ngắn gọn, vì kết quả sẽ được đọc thành tiếng.

### 4.3 Ngân sách độ trễ mục tiêu

Khoảng **1.5–2.5 giây** từ lúc người dùng nói xong đến lúc nghe tiếng trả lời:

| Bước | Thời gian |
|---|---|
| VAD phát hiện hết câu | 0.3–0.5s |
| ASR | 0.3–0.8s |
| LLM token đầu tiên | 0.5–1s |
| TTS câu đầu tiên | ~0.3s |

---

## 5. Lộ trình triển khai

| Giai đoạn | Thời gian | Kết quả |
|---|---|---|
| **0. Chuẩn bị** | 2–3 ngày | Cài ESP-IDF 5.4, VS Code + ESP-IDF extension. Nối mạch trên breadboard theo bảng ở mục 2.2. |
| **1. Test phần cứng** | 2–3 ngày | Nạp firmware XiaoZhi gốc (board `bread-compact-wifi`) để kiểm tra mic, loa, OLED. Viết thêm sketch test riêng: thu âm rồi phát lại (loopback), vẽ chữ tiếng Việt lên OLED. |
| **2. Server riêng** | 1 tuần | Chạy `xiaozhi-esp32-server` bằng Docker trên PC, cắm ASR/TTS tiếng Việt và LLM. Trỏ firmware về server này. |
| **3. Custom firmware** | 2–4 tuần | Fork repo, tạo board riêng `boards/my-board/`. Đổi giao diện OLED, wake word, tên trợ lý, thêm MCP tool điều khiển relay và đọc cảm biến (DHT22/BME280 qua I2C dùng chung bus với OLED). |
| **4. Server tự viết** (tùy chọn) | 2–4 tuần | Viết server FastAPI theo pipeline ở mục 4.2, có bộ nhớ hội thoại theo từng thiết bị, tích hợp Home Assistant. |
| **5. Sản phẩm hóa** | 3–6 tuần | Vẽ PCB KiCad, in 3D vỏ, quản lý pin, OTA, bảo mật (WSS/TLS, token cho từng thiết bị, flash encryption). |

---

## 6. Rủi ro chính và cách xử lý

| Rủi ro | Cách xử lý |
|---|---|
| Tiếng vọng hoặc tự kích hoạt khi loa đang phát | Cách âm mic, tắt mic khi đang phát nếu không có AEC, hoặc bật AEC với tín hiệu tham chiếu (XiaoZhi có hỗ trợ). |
| ASR tiếng Việt kém trong môi trường ồn | Dùng Whisper large-v3-turbo hoặc dịch vụ cloud của Việt Nam, kèm AGC phía thiết bị. |
| OLED 128x64 hiển thị được ít chữ | Cho phụ đề chạy ngang, dùng biểu cảm dạng icon. Sau này có thể nâng lên LCD ST7789 1.54". |
| Tiếng rè ở loa | Thêm tụ lọc nguồn, tắt ampli qua chân SD khi không phát. |

---

## 7. Việc tiếp theo

- [ ] Mua đủ linh kiện theo BOM (mục 2.1)
- [ ] Cài ESP-IDF 5.4 và nối mạch breadboard (mục 2.2)
- [ ] Nạp firmware XiaoZhi gốc để test phần cứng
- [ ] Dựng project test riêng: loopback mic → loa, chữ tiếng Việt trên OLED
- [ ] Chạy `xiaozhi-esp32-server` bằng Docker và kết nối thiết bị
