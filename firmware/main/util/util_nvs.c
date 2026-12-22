#include "util_nvs.h"
#include "app_cfg.h"

#include "nvs.h"
#include "nvs_flash.h"
#include "esp_log.h"

#define NVS_NAMESPACE "ledcfg"
#define TAG "CFG"

#define KEY_BR_SP   "br_sp_mv"
#define KEY_FB      "dac2_fb"
#define KEY_TWARN   "t_warn_c"
#define KEY_TMAX    "t_max_c"
#define KEY_KP      "kp_q16"
#define KEY_KI      "ki_q16"
#define KEY_EN      "enabled"

void util_nvs_defaults(led_cfg_t *cfg)
{
    cfg->br_sp_mv = CFG_BR_SP_MV_DEFAULT;
    cfg->dac2_fb  = CFG_DAC2_DEFAULT;
    cfg->t_warn_c = CFG_TWARN_C_DEFAULT;
    cfg->t_max_c  = CFG_TMAX_C_DEFAULT;
    cfg->kp_q16   = CFG_KP_Q16_DEFAULT;
    cfg->ki_q16   = CFG_KI_Q16_DEFAULT;
    cfg->enabled  = 0;
}

esp_err_t util_nvs_load(led_cfg_t *cfg)
{
    util_nvs_defaults(cfg);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "no NVS namespace yet; using defaults");
        return err;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open: %s", esp_err_to_name(err));
        return err;
    }

    uint16_t u16;
    uint8_t  u8;
    int8_t   i8;
    int32_t  i32;

    if (nvs_get_u16(h, KEY_BR_SP, &u16) == ESP_OK) cfg->br_sp_mv = u16;
    if (nvs_get_u8 (h, KEY_FB,    &u8 ) == ESP_OK) cfg->dac2_fb  = u8;
    if (nvs_get_i8 (h, KEY_TWARN, &i8 ) == ESP_OK) cfg->t_warn_c = i8;
    if (nvs_get_i8 (h, KEY_TMAX,  &i8 ) == ESP_OK) cfg->t_max_c  = i8;
    if (nvs_get_i32(h, KEY_KP,    &i32) == ESP_OK) cfg->kp_q16   = i32;
    if (nvs_get_i32(h, KEY_KI,    &i32) == ESP_OK) cfg->ki_q16   = i32;
    if (nvs_get_u8 (h, KEY_EN,    &u8 ) == ESP_OK) cfg->enabled  = u8;

    nvs_close(h);
    return ESP_OK;
}

esp_err_t util_nvs_save(const led_cfg_t *cfg)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open rw: %s", esp_err_to_name(err));
        return err;
    }

    err  = nvs_set_u16(h, KEY_BR_SP, cfg->br_sp_mv);
    err |= nvs_set_u8 (h, KEY_FB,    cfg->dac2_fb);
    err |= nvs_set_i8 (h, KEY_TWARN, cfg->t_warn_c);
    err |= nvs_set_i8 (h, KEY_TMAX,  cfg->t_max_c);
    err |= nvs_set_i32(h, KEY_KP,    cfg->kp_q16);
    err |= nvs_set_i32(h, KEY_KI,    cfg->ki_q16);
    err |= nvs_set_u8 (h, KEY_EN,    cfg->enabled);

    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);

    if (err != ESP_OK) ESP_LOGE(TAG, "save: %s", esp_err_to_name(err));
    else               ESP_LOGI(TAG, "saved");
    return err;
}
