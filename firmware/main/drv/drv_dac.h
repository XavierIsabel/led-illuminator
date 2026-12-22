#pragma once

#include <stdint.h>
#include "esp_err.h"

/* Initialize both DAC channels.
 *   - DAC2 (FB) is brought up to OFF code first, then ramped to cfg_fb_code.
 *   - DAC1 (DIM) is left at 0.
 * The ramp direction is ALWAYS from OFF-code downward — this guarantees
 * I_LED is monotonically non-decreasing during boot and never overshoots. */
esp_err_t drv_dac_init(uint8_t cfg_fb_code);

/* Set DIM code directly (0..255). No rate limiting — caller is the control loop. */
void drv_dac_set_dim(uint8_t code);

/* Reprogram DAC2 to a new FB bias. Safely ramps (up or down) in small steps
 * with a short delay between steps to avoid current surges.
 * Blocks for a few ms. Must NOT be called while the brightness loop is
 * running against this DAC without a higher-level enable gate. */
esp_err_t drv_dac_reprogram_fb(uint8_t new_code);

/* Force DIM=0 immediately (used by thermal cutoff path). */
void drv_dac_kill_dim(void);

uint8_t drv_dac_get_dim(void);
uint8_t drv_dac_get_fb(void);
