#include "app_imu.h"
#include "app_ctrl.h"
#include "app_cfg.h"
#include "drv_lsm6dso.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"

#define TAG "IMU"

static ringbuf_t *s_rb;

static void task_imu(void *arg)
{
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(1000 / CFG_RATE_IMU_HZ);
    TickType_t next = xTaskGetTickCount();
    uint32_t drops = 0, consecutive_fail = 0;

    for (;;) {
        vTaskDelayUntil(&next, period);

        imu_sample_t s;
        if (drv_lsm6dso_read(&s) != ESP_OK) {
            if (++consecutive_fail > (uint32_t)CFG_RATE_IMU_HZ) {
                app_ctrl_set_fault(FAULT_IMU_LOST);
            }
            continue;
        }
        consecutive_fail = 0;
        app_ctrl_clr_fault(FAULT_IMU_LOST);

        s.t_ms = (uint32_t)(esp_timer_get_time() / 1000);

        if (!ringbuf_push(s_rb, &s)) {
            if ((++drops % CFG_RATE_IMU_HZ) == 0) {
                ESP_LOGW(TAG, "ringbuf full; %u samples dropped", (unsigned)drops);
            }
        }
    }
}

void app_imu_start(ringbuf_t *rb)
{
    s_rb = rb;
    xTaskCreatePinnedToCore(task_imu, "imu",
                            CFG_TASK_STACK_IMU, NULL,
                            CFG_TASK_PRIO_IMU, NULL, tskNO_AFFINITY);
}
