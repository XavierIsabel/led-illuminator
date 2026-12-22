#include "drv_i2c.h"
#include "app_cfg.h"

#include "driver/i2c.h"
#include "esp_log.h"

#define TAG "I2C"
#define I2C_TIMEOUT_MS 50

esp_err_t drv_i2c_init(void)
{
    i2c_config_t cfg = {
        .mode             = I2C_MODE_MASTER,
        .sda_io_num       = CFG_I2C_SDA_GPIO,
        .scl_io_num       = CFG_I2C_SCL_GPIO,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,   /* internal ~45 kΩ */
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = CFG_I2C_FREQ_HZ,
    };
    esp_err_t err = i2c_param_config(CFG_I2C_PORT, &cfg);
    if (err != ESP_OK) return err;
    err = i2c_driver_install(CFG_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "I2C%d init OK (SDA=%d SCL=%d @ %d Hz, internal PU)",
             CFG_I2C_PORT, CFG_I2C_SDA_GPIO, CFG_I2C_SCL_GPIO, CFG_I2C_FREQ_HZ);
    return ESP_OK;
}

esp_err_t drv_i2c_write_read(uint8_t dev_addr,
                             const uint8_t *wbuf, size_t wlen,
                             uint8_t *rbuf, size_t rlen)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (dev_addr << 1) | I2C_MASTER_WRITE, true);
    if (wlen) i2c_master_write(cmd, wbuf, wlen, true);
    if (rlen) {
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (dev_addr << 1) | I2C_MASTER_READ, true);
        if (rlen > 1) i2c_master_read(cmd, rbuf, rlen - 1, I2C_MASTER_ACK);
        i2c_master_read_byte(cmd, rbuf + rlen - 1, I2C_MASTER_NACK);
    }
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(CFG_I2C_PORT, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    return err;
}

esp_err_t drv_i2c_write(uint8_t dev_addr, const uint8_t *buf, size_t len)
{
    return drv_i2c_write_read(dev_addr, buf, len, NULL, 0);
}
