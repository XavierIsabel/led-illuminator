#include "app_brightness.h"
#include "app_ctrl.h"
#include "app_cfg.h"
#include "drv_adc.h"
#include "drv_dac.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define TAG "CTRL"
#define DAC_MAX 255

/* PI in integer Q16.16:
 *   error_mv : int32 (small, headroom huge)
 *   integ    : int32 (Q16.16 DAC-code domain; clamped [0..DAC_MAX<<16])
 *   u_out    = (kp_q16 * error_mv) + integ     -> Q16.16 DAC code
 */
static void task_brightness(void *arg)
{
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(1000 / CFG_RATE_BRIGHT_HZ);
    const int32_t DAC_MAX_Q16 = (int32_t)DAC_MAX << 16;

    int32_t integ_q16 = 0;

    for (;;) {
        uint32_t mv;
        if (drv_adc_read_als_mv(&mv) != ESP_OK) {
            drv_dac_kill_dim();
            vTaskDelay(period);
            continue;
        }
        app_ctrl_update_telem_als(mv);

        if (!app_ctrl_is_enabled()) {
            /* reset integrator so we don't slam on enable */
            integ_q16 = 0;
            drv_dac_kill_dim();
            vTaskDelay(period);
            continue;
        }

        int32_t sp    = (int32_t)app_ctrl_get_br_sp_mv();
        int32_t e_mv  = sp - (int32_t)mv;
        int32_t kp    = app_ctrl_get_kp_q16();
        int32_t ki    = app_ctrl_get_ki_q16();

        /* dt = 1 / CFG_RATE_BRIGHT_HZ seconds. Express in Q16: (65536 / rate). */
        int32_t dt_q16 = 65536 / CFG_RATE_BRIGHT_HZ;

        /* Integrator update: integ += ki * e * dt
         * ki [Q16] * e [int] = Q16
         * (Q16 * Q16) >> 16 = Q16 */
        int64_t di = (int64_t)ki * (int64_t)e_mv;
        di = (di * dt_q16) >> 16;
        integ_q16 += (int32_t)di;

        /* anti-windup: clamp integ so that kp*e + integ stays inside [0, DAC_MAX<<16] */
        int64_t p_term = (int64_t)kp * (int64_t)e_mv;     /* Q16 */
        int64_t u_q16  = p_term + (int64_t)integ_q16;
        if (u_q16 > DAC_MAX_Q16) {
            integ_q16 -= (int32_t)(u_q16 - DAC_MAX_Q16);
            u_q16 = DAC_MAX_Q16;
        } else if (u_q16 < 0) {
            integ_q16 += (int32_t)(-u_q16);
            u_q16 = 0;
        }

        /* Apply throttle (multiplicative, Q16). */
        int32_t throttle = app_ctrl_get_throttle_q16();
        int64_t cmd_q16  = (u_q16 * (int64_t)throttle) >> 16;
        if (cmd_q16 < 0)              cmd_q16 = 0;
        if (cmd_q16 > DAC_MAX_Q16)    cmd_q16 = DAC_MAX_Q16;

        uint8_t code = (uint8_t)(cmd_q16 >> 16);
        drv_dac_set_dim(code);

        vTaskDelay(period);
    }
}

void app_brightness_start(void)
{
    xTaskCreatePinnedToCore(task_brightness, "bright",
                            CFG_TASK_STACK_BRIGHT, NULL,
                            CFG_TASK_PRIO_BRIGHT, NULL, tskNO_AFFINITY);
}
