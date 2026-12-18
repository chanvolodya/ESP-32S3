#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_psram.h"
#include "oled.h"

/* Chân nối theo KE_HOACH.md (giống board bread-compact-wifi của XiaoZhi) */
#define OLED_SDA_GPIO 41
#define OLED_SCL_GPIO 42

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "ESP-AI OLED test, PSRAM: %u KB", (unsigned)(esp_psram_get_size() / 1024));

    uint8_t addr = 0;
    esp_err_t err = oled_init(OLED_SDA_GPIO, OLED_SCL_GPIO, &addr);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Khoi tao OLED that bai: %s", esp_err_to_name(err));
        return;
    }
    ESP_LOGI(TAG, "OLED OK tai dia chi 0x%02X", addr);

    char line[24];
    int ball_x = 10, ball_y = 40, vx = 2, vy = 1;

    while (1) {
        oled_clear();

        /* Tiêu đề cỡ chữ x2 */
        oled_text(28, 0, "ESP-AI", 2);

        snprintf(line, sizeof(line), "OLED OK  addr 0x%02X", addr);
        oled_text(0, 18, line, 1);

        uint32_t sec = (uint32_t)(esp_timer_get_time() / 1000000);
        snprintf(line, sizeof(line), "Uptime: %02lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
        oled_text(0, 28, line, 1);

        /* Khung + quả bóng nảy để kiểm tra toàn bộ vùng hiển thị */
        oled_rect(0, 38, 128, 26, false);
        oled_rect(ball_x, ball_y, 4, 4, true);
        ball_x += vx;
        ball_y += vy;
        if (ball_x <= 1 || ball_x >= 128 - 5) vx = -vx;
        if (ball_y <= 39 || ball_y >= 64 - 5) vy = -vy;

        oled_flush();
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
