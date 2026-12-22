#include "drv_lsm6dso.h"
#include "drv_i2c.h"
#include "app_cfg.h"

#include "esp_log.h"
#include <string.h>

#define TAG "IMU"

/* --- register map (subset) --- */
#define REG_WHO_AM_I       0x0F
#define REG_CTRL1_XL       0x10
#define REG_CTRL2_G        0x11
#define REG_CTRL3_C        0x12
#define REG_CTRL4_C        0x13
#define REG_CTRL5_C        0x14
#define REG_CTRL6_C        0x15
#define REG_STATUS         0x1E
#define REG_OUTX_L_G       0x22   /* gyro X low */
#define REG_OUTX_L_XL      0x28   /* accel X low */

/* CTRL1_XL: ODR_XL[3:0]=0100 → 104 Hz, FS_XL[1:0]=00 → ±2g, LPF2_XL_EN=0 */
#define CTRL1_XL_104HZ_2G  0x40
/* CTRL2_G: ODR_G[3:0]=0100 → 104 Hz, FS_G[1:0]=00 → ±250 dps */
#define CTRL2_G_104HZ_250  0x40
/* CTRL3_C: IF_INC=1 (auto-incrementing address), BDU=1 */
#define CTRL3_C_BDU_IFINC  0x44
/* STATUS: XLDA | GDA */
#define STATUS_XLDA        0x01
#define STATUS_GDA         0x02

static esp_err_t reg_write(uint8_t reg, uint8_t val)
{
    uint8_t b[2] = { reg, val };
    return drv_i2c_write(LSM6DSO_I2C_ADDR, b, 2);
}

static esp_err_t reg_read(uint8_t reg, uint8_t *buf, size_t n)
{
    return drv_i2c_write_read(LSM6DSO_I2C_ADDR, &reg, 1, buf, n);
}

esp_err_t drv_lsm6dso_init(void)
{
    uint8_t who = 0;
    esp_err_t err = reg_read(REG_WHO_AM_I, &who, 1);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WHO_AM_I read failed: %s", esp_err_to_name(err));
        return err;
    }
    if (who != 0x6C) {
        ESP_LOGE(TAG, "WHO_AM_I=0x%02X (expected 0x6C)", who);
        return ESP_ERR_INVALID_RESPONSE;
    }
    ESP_LOGI(TAG, "LSM6DSO detected (WHO_AM_I=0x%02X)", who);

    /* Soft reset */
    err = reg_write(REG_CTRL3_C, 0x01);
    if (err != ESP_OK) return err;

    /* Wait for SW reset to clear */
    for (int i = 0; i < 50; ++i) {
        uint8_t c3 = 0;
        if (reg_read(REG_CTRL3_C, &c3, 1) == ESP_OK && (c3 & 0x01) == 0) break;
    }

    err  = reg_write(REG_CTRL3_C, CTRL3_C_BDU_IFINC);
    err |= reg_write(REG_CTRL1_XL, CTRL1_XL_104HZ_2G);
    err |= reg_write(REG_CTRL2_G,  CTRL2_G_104HZ_250);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "config writes failed");
        return err;
    }
    ESP_LOGI(TAG, "configured: XL 104Hz ±2g, G 104Hz ±250dps, BDU on");
    return ESP_OK;
}

bool drv_lsm6dso_data_ready(void)
{
    uint8_t status = 0;
    if (reg_read(REG_STATUS, &status, 1) != ESP_OK) return false;
    return (status & (STATUS_XLDA | STATUS_GDA)) == (STATUS_XLDA | STATUS_GDA);
}

esp_err_t drv_lsm6dso_read(imu_sample_t *s)
{
    /* Read G then XL contiguously: OUTX_L_G..OUTZ_H_XL = 12 bytes starting at 0x22. */
    uint8_t buf[12];
    esp_err_t err = reg_read(REG_OUTX_L_G, buf, sizeof buf);
    if (err != ESP_OK) return err;
    s->gx = (int16_t)((uint16_t)buf[0]  | ((uint16_t)buf[1]  << 8));
    s->gy = (int16_t)((uint16_t)buf[2]  | ((uint16_t)buf[3]  << 8));
    s->gz = (int16_t)((uint16_t)buf[4]  | ((uint16_t)buf[5]  << 8));
    s->ax = (int16_t)((uint16_t)buf[6]  | ((uint16_t)buf[7]  << 8));
    s->ay = (int16_t)((uint16_t)buf[8]  | ((uint16_t)buf[9]  << 8));
    s->az = (int16_t)((uint16_t)buf[10] | ((uint16_t)buf[11] << 8));
    return ESP_OK;
}
