#include "app_cfg.h"
#include "app_ctrl.h"
#include "app_thermal.h"
#include "app_brightness.h"
#include "app_imu.h"

#include "drv_adc.h"
#include "drv_dac.h"
#include "drv_i2c.h"
#include "drv_lsm6dso.h"
#include "drv_therm.h"

#include "ble_nus.h"
#include "ble_proto.h"

#include "util_nvs.h"
#include "util_ringbuf.h"

#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "BOOT"

/* IMU ringbuf storage (static so no heap alloc before scheduler starts). */
static imu_sample_t s_imu_storage[CFG_IMU_RINGBUF_SAMPLES];
static ringbuf_t    s_imu_rb;

void app_main(void)
{
    ESP_LOGI(TAG, "led-source booting");

    /* 1. NVS */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    /* 2. Load config */
    led_cfg_t cfg;
    util_nvs_load(&cfg);
    ESP_LOGI(TAG, "cfg: br=%u fb=%u twarn=%d tmax=%d en=%d",
             cfg.br_sp_mv, cfg.dac2_fb, cfg.t_warn_c, cfg.t_max_c, cfg.enabled);

    /* 3. DAC — SAFETY CRITICAL: DAC2 starts at OFF and ramps DOWN to target. */
    ESP_ERROR_CHECK(drv_dac_init(cfg.dac2_fb));

    /* 4. ADC */
    ESP_ERROR_CHECK(drv_adc_init());

    /* 5. I²C + IMU */
    ESP_ERROR_CHECK(drv_i2c_init());
    err = drv_lsm6dso_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LSM6DSO init failed; continuing with IMU_LOST fault latched");
    }

    /* 6. Shared control state */
    app_ctrl_init(&cfg);
    if (err != ESP_OK) app_ctrl_set_fault(FAULT_IMU_LOST);

    /* 7. First thermistor read — refuse to enable DIM if already too hot. */
    {
        uint32_t mv = 0;
        if (drv_adc_read_therm_mv(&mv) == ESP_OK) {
            float t = drv_therm_mv_to_celsius(mv);
            ESP_LOGI(TAG, "boot temp: %.2f °C (adc %u mV)", t, (unsigned)mv);
            if (t >= (float)cfg.t_max_c) {
                app_ctrl_set_fault(FAULT_OVERTEMP);
                app_ctrl_set_enabled(false);
                ESP_LOGE(TAG, "boot temp >= T_max; DIM forced off until fault cleared");
            }
        } else {
            app_ctrl_set_fault(FAULT_ADC_FAIL);
        }
    }

    /* 8. IMU ringbuf */
    if (!ringbuf_init(&s_imu_rb, s_imu_storage,
                      sizeof(imu_sample_t), CFG_IMU_RINGBUF_SAMPLES)) {
        ESP_LOGE(TAG, "ringbuf init failed");
        abort();
    }

    /* 9. Spawn tasks */
    app_thermal_start();
    app_brightness_start();
    app_imu_start(&s_imu_rb);

    /* 10. BLE up + advertising */
    ble_nus_start(&s_imu_rb, ble_proto_handle);

    ESP_LOGI(TAG, "boot complete; DIM=%u FB=%u enabled=%d",
             drv_dac_get_dim(), drv_dac_get_fb(), app_ctrl_is_enabled());
}
