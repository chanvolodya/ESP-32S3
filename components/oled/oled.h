#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define OLED_WIDTH  128
#define OLED_HEIGHT 64

/* Quét bus I2C, tìm SSD1306 (0x3C/0x3D) và khởi tạo màn hình. */
esp_err_t oled_init(int sda_gpio, int scl_gpio, uint8_t *found_addr);

void oled_clear(void);
void oled_pixel(int x, int y, bool on);
void oled_rect(int x, int y, int w, int h, bool fill);
/* Vẽ chuỗi ASCII, font 5x7 (ô 6x8), scale = 1, 2, 3... */
void oled_text(int x, int y, const char *s, int scale);
/* Đẩy framebuffer lên màn hình. */
esp_err_t oled_flush(void);
