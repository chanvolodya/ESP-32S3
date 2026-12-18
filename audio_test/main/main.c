/*
 * audio_test - Bước 1: kiểm tra mic INMP441.
 * Đọc mic qua I2S0, tính mức âm lượng, hiển thị VU meter + biểu đồ lên OLED và in log.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "mic.h"
#include "oled.h"

/* Chân nối theo KE_HOACH.md mục 2.2 */
#define MIC_WS_GPIO   4
#define MIC_SCK_GPIO  5
#define MIC_SD_GPIO   6
#define OLED_SDA_GPIO 41
#define OLED_SCL_GPIO 42

#define BLOCK_SAMPLES 512                 // 32ms mỗi khối ở 16kHz
#define FULL_SCALE_24 8388608.0f          // 2^23: biên độ tối đa của mẫu 24-bit
/* INMP441: độ nhạy -26 dBFS tại 94 dB SPL  =>  SPL ≈ dBFS + 120 */
#define DBFS_TO_SPL   120.0f
#define SPL_MIN       30.0f               // thang hiển thị trên OLED
#define SPL_MAX       100.0f

static const char *TAG = "audio_test";
static int32_t s_buf[BLOCK_SAMPLES];
static uint8_t s_history[OLED_WIDTH];     // lịch sử mức âm (pixel) cho biểu đồ cuộn

static int spl_to_px(float spl, int max_px)
{
    float r = (spl - SPL_MIN) / (SPL_MAX - SPL_MIN);
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    return (int)(r * max_px + 0.5f);
}

static void draw_screen(float spl, float peak_hold_spl, bool no_data)
{
    char line[24];
    oled_clear();
    oled_text(0, 0, "MIC INMP441", 1);

    if (no_data) {
        oled_text(0, 16, "NO DATA", 2);
        oled_text(0, 40, "Kiem tra SD/WS/SCK", 1);
        oled_text(0, 50, "va nguon 3V3", 1);
        oled_flush();
        return;
    }

    snprintf(line, sizeof(line), "%3.0f dB", spl);
    oled_text(0, 10, line, 2);
    oled_text(90, 14, "SPL", 1);

    /* Thanh VU (y 28..35) + vạch peak hold */
    oled_rect(0, 28, 128, 8, false);
    int w = spl_to_px(spl, 126);
    if (w > 0) oled_rect(1, 29, w, 6, true);
    int pk = spl_to_px(peak_hold_spl, 126);
    oled_rect(pk, 27, 1, 10, true);

    /* Biểu đồ cuộn (y 40..63): mỗi cột là một khối 32ms */
    for (int x = 0; x < OLED_WIDTH; x++) {
        int h = s_history[x];
        for (int y = 0; y < h; y++) {
            oled_pixel(x, 63 - y, true);
        }
    }
    oled_flush();
}

void app_main(void)
{
    uint8_t addr = 0;
    bool has_oled = (oled_init(OLED_SDA_GPIO, OLED_SCL_GPIO, &addr) == ESP_OK);
    if (!has_oled) {
        ESP_LOGW(TAG, "Khong co OLED, chi in log");
    }

    if (mic_init(MIC_WS_GPIO, MIC_SCK_GPIO, MIC_SD_GPIO) != ESP_OK) {
        ESP_LOGE(TAG, "Khoi tao mic that bai");
        return;
    }

    float dc = 0;              // ước lượng thành phần DC (offset) của mic
    float peak_hold = 0;       // SPL cao nhất gần đây, giảm dần
    int64_t last_log = 0;
    int block = 0;

    while (1) {
        if (mic_read(s_buf, BLOCK_SAMPLES) != ESP_OK) {
            continue;
        }

        double sum_sq = 0;
        float peak = 0;
        int32_t raw_min = INT32_MAX, raw_max = INT32_MIN;
        int zeros = 0;

        for (int i = 0; i < BLOCK_SAMPLES; i++) {
            int32_t raw = s_buf[i];
            if (raw < raw_min) raw_min = raw;
            if (raw > raw_max) raw_max = raw;
            if (raw == 0) zeros++;

            float s = (float)(raw >> 8);          // 24-bit có dấu
            dc += (s - dc) * (1.0f / 4096.0f);    // lọc thông cao đơn giản: bỏ offset DC
            float x = s - dc;
            sum_sq += (double)x * x;
            float ax = fabsf(x);
            if (ax > peak) peak = ax;
        }

        float rms = sqrtf((float)(sum_sq / BLOCK_SAMPLES));
        float dbfs = (rms > 1.0f) ? 20.0f * log10f(rms / FULL_SCALE_24) : -138.0f;
        float peak_dbfs = (peak > 1.0f) ? 20.0f * log10f(peak / FULL_SCALE_24) : -138.0f;
        float spl = dbfs + DBFS_TO_SPL;
        /* Mic không gửi gì: toàn 0, hoặc dây SD lơ lửng (giá trị không đổi) */
        bool no_data = (zeros == BLOCK_SAMPLES) || (raw_min == raw_max);

        peak_hold -= 0.5f;                        // giảm ~15 dB/giây
        if (spl > peak_hold) peak_hold = spl;

        memmove(s_history, s_history + 1, OLED_WIDTH - 1);
        s_history[OLED_WIDTH - 1] = no_data ? 0 : (uint8_t)spl_to_px(spl, 24);

        /* Vẽ mỗi 2 khối (~15 khung/giây) để I2C không chiếm hết thời gian */
        if (has_oled && (++block % 2 == 0)) {
            draw_screen(spl, peak_hold, no_data);
        }

        int64_t now = esp_timer_get_time();
        if (now - last_log > 500000) {
            last_log = now;
            if (no_data) {
                ESP_LOGW(TAG, "NO DATA: raw min=%ld max=%ld zeros=%d/%d", (long)raw_min, (long)raw_max, zeros, BLOCK_SAMPLES);
            } else {
                ESP_LOGI(TAG, "rms=%6.1f dBFS  ~%5.1f dB SPL  peak=%6.1f dBFS  dc=%7.0f  raw[%ld..%ld]",
                         dbfs, spl, peak_dbfs, dc, (long)raw_min, (long)raw_max);
            }
        }
    }
}
