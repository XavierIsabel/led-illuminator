#pragma once

#include "drv_lsm6dso.h"
#include "util_ringbuf.h"

/* Spawn the 104 Hz IMU task; samples are pushed to the ringbuf returned here.
 * The BLE TX task drains it. */
void app_imu_start(ringbuf_t *rb);
