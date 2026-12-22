#include "drv_adc.h"
#include "app_cfg.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"

#define TAG "ADC"

static adc_oneshot_unit_handle_t s_unit;
static adc_cali_handle_t         s_cali_therm;
static adc_cali_handle_t         s_cali_als;

static esp_err_t make_cali(adc_channel_t ch, adc_cali_handle_t *out)
{
    adc_cali_line_fitting_config_t cfg = {
        .unit_id  = CFG_ADC_UNIT,
        .atten    = CFG_ADC_ATTEN,
        .bitwidth = CFG_ADC_BITS,
    };
    (void)ch;
    return adc_cali_create_scheme_line_fitting(&cfg, out);
}

esp_err_t drv_adc_init(void)
{
    adc_oneshot_unit_init_cfg_t ucfg = {
        .unit_id = CFG_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&ucfg, &s_unit));

    adc_oneshot_chan_cfg_t ccfg = {
        .atten    = CFG_ADC_ATTEN,
        .bitwidth = CFG_ADC_BITS,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_unit, CFG_ADC_CH_THERM, &ccfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_unit, CFG_ADC_CH_ALS,   &ccfg));

    ESP_ERROR_CHECK(make_cali(CFG_ADC_CH_THERM, &s_cali_therm));
    ESP_ERROR_CHECK(make_cali(CFG_ADC_CH_ALS,   &s_cali_als));

    ESP_LOGI(TAG, "ADC1 init OK (therm ch%d, als ch%d, atten 12dB)",
             CFG_ADC_CH_THERM, CFG_ADC_CH_ALS);
    return ESP_OK;
}

static esp_err_t read_avg(adc_channel_t ch, adc_cali_handle_t cali, uint32_t *mv_out)
{
    uint32_t sum = 0;
    for (int i = 0; i < DRV_ADC_AVG_N; ++i) {
        int raw;
        esp_err_t err = adc_oneshot_read(s_unit, ch, &raw);
        if (err != ESP_OK) return err;
        int mv;
        err = adc_cali_raw_to_voltage(cali, raw, &mv);
        if (err != ESP_OK) return err;
        sum += (uint32_t)mv;
    }
    *mv_out = sum / DRV_ADC_AVG_N;
    return ESP_OK;
}

esp_err_t drv_adc_read_therm_mv(uint32_t *mv_out)
{
    return read_avg(CFG_ADC_CH_THERM, s_cali_therm, mv_out);
}

esp_err_t drv_adc_read_als_mv(uint32_t *mv_out)
{
    return read_avg(CFG_ADC_CH_ALS, s_cali_als, mv_out);
}
