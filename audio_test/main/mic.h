#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define MIC_SAMPLE_RATE 16000

/* Khởi tạo INMP441 trên I2S0 (RX, master, Philips, slot 32-bit, mono kênh trái). */
esp_err_t mic_init(int ws_gpio, int sck_gpio, int sd_gpio);

/* Đọc n mẫu thô 32-bit (dữ liệu 24-bit nằm ở 24 bit cao). Chặn cho tới khi đủ. */
esp_err_t mic_read(int32_t *buf, size_t n);
