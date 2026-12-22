#pragma once

#include <stdint.h>
#include "esp_err.h"

/* Initialize ADC1 oneshot + line-fit calibration for both sensor channels. */
esp_err_t drv_adc_init(void);

/* Read thermistor channel in millivolts (calibrated), averaged over N samples. */
esp_err_t drv_adc_read_therm_mv(uint32_t *mv_out);

/* Read ALS channel in millivolts (calibrated), averaged over N samples. */
esp_err_t drv_adc_read_als_mv(uint32_t *mv_out);

/* Number of software averages per read (compile-time). */
#define DRV_ADC_AVG_N 16
