#include "drv_dac.h"
#include "app_cfg.h"

#include "driver/dac_oneshot.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define TAG "DAC"

static dac_oneshot_handle_t s_dim;
static dac_oneshot_handle_t s_fb;
static uint8_t s_dim_code = 0;
static uint8_t s_fb_code  = CFG_DAC2_CODE_FOR_OFF;

static esp_err_t open_channel(dac_channel_t ch, dac_oneshot_handle_t *out)
{
    dac_oneshot_config_t cfg = { .chan_id = ch };
    return dac_oneshot_new_channel(&cfg, out);
}

esp_err_t drv_dac_init(uint8_t cfg_fb_code)
{
    ESP_ERROR_CHECK(open_channel(CFG_DAC_DIM_CH, &s_dim));
    ESP_ERROR_CHECK(open_channel(CFG_DAC_FB_CH,  &s_fb));

    /* DIM: parked at 0 (off). */
    ESP_ERROR_CHECK(dac_oneshot_output_voltage(s_dim, 0));
    s_dim_code = 0;

    /* FB: start at OFF code (LED off), then ramp DOWN to target bias. */
    ESP_ERROR_CHECK(dac_oneshot_output_voltage(s_fb, CFG_DAC2_CODE_FOR_OFF));
    s_fb_code = CFG_DAC2_CODE_FOR_OFF;
    vTaskDelay(pdMS_TO_TICKS(10));

    if (cfg_fb_code > CFG_DAC2_CODE_FOR_OFF) cfg_fb_code = CFG_DAC2_CODE_FOR_OFF;
    ESP_LOGI(TAG, "DAC2 ramp %u -> %u", s_fb_code, cfg_fb_code);

    while (s_fb_code > cfg_fb_code) {
        s_fb_code--;
        ESP_ERROR_CHECK(dac_oneshot_output_voltage(s_fb, s_fb_code));
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ESP_LOGI(TAG, "DAC2 at %u (DIM still 0)", s_fb_code);
    return ESP_OK;
}

void drv_dac_set_dim(uint8_t code)
{
    s_dim_code = code;
    (void)dac_oneshot_output_voltage(s_dim, code);
}

void drv_dac_kill_dim(void)
{
    s_dim_code = 0;
    (void)dac_oneshot_output_voltage(s_dim, 0);
}

esp_err_t drv_dac_reprogram_fb(uint8_t new_code)
{
    if (new_code > CFG_DAC2_CODE_FOR_OFF) new_code = CFG_DAC2_CODE_FOR_OFF;
    while (s_fb_code != new_code) {
        if (s_fb_code < new_code) s_fb_code++;
        else                       s_fb_code--;
        esp_err_t err = dac_oneshot_output_voltage(s_fb, s_fb_code);
        if (err != ESP_OK) return err;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    ESP_LOGI(TAG, "DAC2 reprogrammed to %u", s_fb_code);
    return ESP_OK;
}

uint8_t drv_dac_get_dim(void) { return s_dim_code; }
uint8_t drv_dac_get_fb(void)  { return s_fb_code;  }
