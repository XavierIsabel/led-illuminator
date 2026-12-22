#include "app_thermal.h"
#include "app_ctrl.h"
#include "app_cfg.h"
#include "drv_adc.h"
#include "drv_therm.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define TAG "THERM"

static void task_thermal(void *arg)
{
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(1000 / CFG_RATE_THERMAL_HZ);
    bool latched = false;

    for (;;) {
        uint32_t mv;
        if (drv_adc_read_therm_mv(&mv) != ESP_OK) {
            app_ctrl_set_fault(FAULT_ADC_FAIL);
            vTaskDelay(period);
            continue;
        }
        app_ctrl_clr_fault(FAULT_ADC_FAIL);

        float   t_c    = drv_therm_mv_to_celsius(mv);
        int8_t  t_warn = app_ctrl_get_t_warn_c();
        int8_t  t_max  = app_ctrl_get_t_max_c();

        app_ctrl_update_telem_t(t_c);

        int32_t throttle = 65536;   /* Q16: 1.0 */
        if (latched) {
            throttle = 0;
            if (t_c <= (float)(t_warn - CFG_T_CLEAR_HYST_C)
                && (app_ctrl_get_fault() & FAULT_OVERTEMP) == 0) {
                /* fault was cleared externally AND temp fell enough */
                latched = false;
                throttle = 65536;
                ESP_LOGW(TAG, "overtemp latch released at %.1f °C", t_c);
            }
        } else if (t_c >= (float)t_max) {
            throttle = 0;
            latched  = true;
            app_ctrl_set_fault(FAULT_OVERTEMP);
            ESP_LOGE(TAG, "OVERTEMP %.1f °C >= %d; DIM cut, fault latched", t_c, t_max);
        } else if (t_c > (float)t_warn) {
            /* linear decay from 1.0 @ T_warn to 0 @ T_max */
            float span = (float)(t_max - t_warn);
            float frac = 1.0f - (t_c - (float)t_warn) / span;
            if (frac < 0.0f) frac = 0.0f;
            if (frac > 1.0f) frac = 1.0f;
            throttle = (int32_t)(frac * 65536.0f);
        }

        app_ctrl_set_throttle_q16(throttle);
        vTaskDelay(period);
    }
}

void app_thermal_start(void)
{
    xTaskCreatePinnedToCore(task_thermal, "thermal",
                            CFG_TASK_STACK_THERMAL, NULL,
                            CFG_TASK_PRIO_THERMAL, NULL, tskNO_AFFINITY);
}
