#pragma once

/* Spawn the 20 Hz PI brightness task. Reads throttle_q16 from app_ctrl
 * and drives DAC1. Idles (DIM=0) while !app_ctrl_is_enabled(). */
void app_brightness_start(void);
