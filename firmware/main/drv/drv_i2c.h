#pragma once

#include <stdint.h>
#include "esp_err.h"

/* Init I²C master on the configured port/pins with internal pull-ups. */
esp_err_t drv_i2c_init(void);

/* Raw write-then-read (repeated-start). */
esp_err_t drv_i2c_write_read(uint8_t dev_addr,
                             const uint8_t *wbuf, size_t wlen,
                             uint8_t *rbuf, size_t rlen);

/* Raw write. */
esp_err_t drv_i2c_write(uint8_t dev_addr, const uint8_t *buf, size_t len);
