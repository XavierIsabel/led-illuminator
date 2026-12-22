#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "util_nvs.h"

/* Shared control state exposed to BLE and the three control tasks.
 * Values read/written concurrently are primitive types accessed atomically
 * via the helpers below. */

void app_ctrl_init(const led_cfg_t *cfg_from_nvs);

/* --- live config (mutable from BLE) --- */
void     app_ctrl_set_br_sp_mv(uint16_t v);
uint16_t app_ctrl_get_br_sp_mv(void);

void     app_ctrl_set_t_warn_c(int8_t v);
int8_t   app_ctrl_get_t_warn_c(void);

void     app_ctrl_set_t_max_c(int8_t v);
int8_t   app_ctrl_get_t_max_c(void);

void     app_ctrl_set_kp_q16(int32_t v);
int32_t  app_ctrl_get_kp_q16(void);

void     app_ctrl_set_ki_q16(int32_t v);
int32_t  app_ctrl_get_ki_q16(void);

/* --- master enable --- */
void app_ctrl_set_enabled(bool en);
bool app_ctrl_is_enabled(void);

/* --- thermal owns throttle, brightness reads --- */
/* Value in Q16.16: 0 = cut, 65536 = full. Only app_thermal writes this. */
void    app_ctrl_set_throttle_q16(int32_t v);
int32_t app_ctrl_get_throttle_q16(void);

/* --- fault bitfield --- */
void    app_ctrl_set_fault(uint8_t mask);    /* OR-in */
void    app_ctrl_clr_fault(uint8_t mask);
uint8_t app_ctrl_get_fault(void);

/* --- telemetry snapshot (written by readers, read by BLE task) --- */
typedef struct {
    float    t_c;
    uint32_t als_mv;
    uint8_t  dim;
    uint8_t  fb;
    int32_t  throttle_q16;
    uint8_t  fault;
} app_telem_t;

void app_ctrl_snapshot(app_telem_t *out);
void app_ctrl_update_telem_t(float t_c);
void app_ctrl_update_telem_als(uint32_t mv);

/* Build a single config record for NVS SAVE from live state. */
void app_ctrl_fill_cfg(led_cfg_t *cfg);
