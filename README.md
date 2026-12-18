# ESP-32S3
IOT AI Project

Trợ lý giọng nói AI kiểu XiaoZhi, tự custom trên **ESP32-S3-N16R8** với mic **INMP441**, ampli **MAX98357A** và **OLED 0.96" SSD1306**.

Kế hoạch chi tiết (phần cứng, firmware, server, lộ trình): [KE_HOACH.md](KE_HOACH.md)

Nhật ký các bước đã làm và giải thích code: [PROCESS.md](PROCESS.md)

Hướng dẫn cho AI agent (Claude Code, Codex, Cursor...): [AGENTS.md](AGENTS.md)

## Cấu trúc

| Thư mục | Nội dung |
|---|---|
| [oled_test/](oled_test/) | Chương trình ESP-IDF test OLED: quét I2C, hiển thị chữ và hình động |
| [audio_test/](audio_test/) | Test mic INMP441: đo mức âm (dB SPL), hiển thị VU meter và biểu đồ trên OLED |
| [components/oled/](components/oled/) | Driver OLED SSD1306 dùng chung cho các project |
| [scripts/](scripts/) | `setup.sh` (cài môi trường), `serial_log.py` (đọc log không reset) |
| [docs/](docs/) | Sơ đồ nối dây |

## Sơ đồ nối OLED

| OLED | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO41 |
| SCL | GPIO42 |

## Cài đặt trên máy mới

Script kiểm tra và tự cài những gì còn thiếu: gói apt, quyền cổng serial, ESP-IDF v5.5, toolchain esp32s3, và `.venv` theo [requirements.txt](requirements.txt). Hỗ trợ Ubuntu/Debian.

```bash
scripts/setup.sh --check   # chỉ kiểm tra
scripts/setup.sh           # kiểm tra và cài phần còn thiếu (cần sudo)
```

## Sơ đồ nối dây

![Sơ đồ nối dây](docs/wiring.png)

## Biên dịch và nạp

Cần ESP-IDF v5.5:

```bash
. ~/esp/esp-idf/export.sh
cd oled_test
idf.py set-target esp32s3
idf.py -p /dev/ttyACM0 flash monitor
```
