#pragma once

#include <stdint.h>
#include "esp_err.h"

typedef struct {
    uint16_t br_sp_mv;    /* brightness setpoint (mV on ALS) */
    uint8_t  dac2_fb;     /* DAC2 code for FB bias */
    int8_t   t_warn_c;    /* thermal warn threshold */
    int8_t   t_max_c;     /* thermal cut threshold */
    int32_t  kp_q16;      /* PI Kp in Q16.16 */
    int32_t  ki_q16;      /* PI Ki in Q16.16 */
    uint8_t  enabled;     /* master DIM enable at boot */
} led_cfg_t;

/* Load config from NVS. If any key is missing, apply compile-time defaults
 * and return ESP_ERR_NVS_NOT_FOUND (caller may ignore). */
esp_err_t util_nvs_load(led_cfg_t *cfg);

/* Persist config to NVS. */
esp_err_t util_nvs_save(const led_cfg_t *cfg);

/* Fill cfg with compile-time defaults. */
void util_nvs_defaults(led_cfg_t *cfg);
