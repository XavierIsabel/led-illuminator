#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

/* LSM6DSO at SA0=0 → 7-bit addr 0x6A; SA0=1 → 0x6B.
 * Board-specific: update if schematic pulls SA0 differently. */
#define LSM6DSO_I2C_ADDR 0x6A

typedef struct {
    int16_t ax, ay, az;   /* accel, raw LSB @ ±2g → 0.061 mg/LSB */
    int16_t gx, gy, gz;   /* gyro,  raw LSB @ ±250dps → 8.75 mdps/LSB */
    uint32_t t_ms;        /* host timestamp (esp_timer_get_time/1000) */
} imu_sample_t;

/* Probe WHO_AM_I (expected 0x6C for LSM6DSO / 0x6B for LSM6DSO32 variant),
 * configure ODR 104 Hz on both XL and G, BDU on. */
esp_err_t drv_lsm6dso_init(void);

/* Blocking read of the 6-axis sample. Caller provides timestamp. */
esp_err_t drv_lsm6dso_read(imu_sample_t *s);

/* True if a new sample is ready (reads STATUS_REG). */
bool drv_lsm6dso_data_ready(void);
