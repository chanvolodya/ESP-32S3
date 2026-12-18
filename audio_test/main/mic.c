#include "mic.h"

#include "freertos/FreeRTOS.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "mic";
static i2s_chan_handle_t s_rx;

esp_err_t mic_init(int ws_gpio, int sck_gpio, int sd_gpio)
{
    /* I2S0, ESP32 là master (tạo BCLK và WS cho mic) */
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 6;
    chan_cfg.dma_frame_num = 240; // 240 mẫu = 15ms mỗi buffer DMA ở 16kHz
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, NULL, &s_rx), TAG, "tao kenh I2S RX that bai");

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(MIC_SAMPLE_RATE),
        /* INMP441 xuất 24-bit trong khung 32-bit, chuẩn Philips I2S */
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED, // INMP441 không cần MCLK
            .bclk = sck_gpio,
            .ws = ws_gpio,
            .dout = I2S_GPIO_UNUSED,
            .din = sd_gpio,
            .invert_flags = {0},
        },
    };
    /* Chân L/R của mic nối GND -> mic gửi dữ liệu ở nửa khung khi WS = 0 (kênh trái) */
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx, &std_cfg), TAG, "init I2S std that bai");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx), TAG, "bat I2S that bai");
    ESP_LOGI(TAG, "INMP441 san sang: WS=%d SCK=%d SD=%d, %d Hz", ws_gpio, sck_gpio, sd_gpio, MIC_SAMPLE_RATE);
    return ESP_OK;
}

esp_err_t mic_read(int32_t *buf, size_t n)
{
    size_t bytes_read = 0;
    return i2s_channel_read(s_rx, buf, n * sizeof(int32_t), &bytes_read, portMAX_DELAY);
}
