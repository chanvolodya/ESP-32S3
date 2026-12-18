# ESP-32S3
IOT AI Project

Trợ lý giọng nói AI kiểu XiaoZhi, tự custom trên **ESP32-S3-N16R8** với mic **INMP441**, ampli **MAX98357A** và **OLED 0.96" SSD1306**.

Kế hoạch chi tiết (phần cứng, firmware, server, lộ trình): [KE_HOACH.md](KE_HOACH.md)

## Cấu trúc

| Thư mục | Nội dung |
|---|---|
| [oled_test/](oled_test/) | Chương trình ESP-IDF test OLED: quét I2C, hiển thị chữ và hình động |

## Sơ đồ nối OLED

| OLED | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO41 |
| SCL | GPIO42 |

## Biên dịch và nạp

Cần ESP-IDF v5.5:

```bash
. ~/esp/esp-idf/export.sh
cd oled_test
idf.py set-target esp32s3
idf.py -p /dev/ttyACM0 flash monitor
```
