#include "ble_proto.h"
#include "ble_nus.h"
#include "app_ctrl.h"
#include "app_cfg.h"
#include "drv_dac.h"
#include "util_nvs.h"

#include "esp_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAG "PROTO"

static void send_line(const char *s)
{
    ble_nus_send(s, strlen(s));
}

static void dump_cfg(void)
{
    char buf[160];
    int n = snprintf(buf, sizeof buf,
                     "CFG br=%u fb=%u twarn=%d tmax=%d kp=%ld ki=%ld en=%d\n",
                     (unsigned)app_ctrl_get_br_sp_mv(),
                     (unsigned)drv_dac_get_fb(),
                     (int)app_ctrl_get_t_warn_c(),
                     (int)app_ctrl_get_t_max_c(),
                     (long)app_ctrl_get_kp_q16(),
                     (long)app_ctrl_get_ki_q16(),
                     app_ctrl_is_enabled() ? 1 : 0);
    if (n > 0) ble_nus_send(buf, (size_t)n);
}

static bool starts_with(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

void ble_proto_handle(const char *line)
{
    if (!line || !*line) return;
    ESP_LOGI(TAG, "cmd: %s", line);

    if (starts_with(line, "SET BR ")) {
        long v = strtol(line + 7, NULL, 10);
        if (v < 0 || v > 4095) { send_line("ERR range\n"); return; }
        app_ctrl_set_br_sp_mv((uint16_t)v);
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "SET FB ")) {
        long v = strtol(line + 7, NULL, 10);
        if (v < 0 || v > 255) { send_line("ERR range\n"); return; }
        drv_dac_reprogram_fb((uint8_t)v);
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "SET TWARN ")) {
        long v = strtol(line + 10, NULL, 10);
        if (v < -40 || v > 125) { send_line("ERR range\n"); return; }
        app_ctrl_set_t_warn_c((int8_t)v);
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "SET TMAX ")) {
        long v = strtol(line + 9, NULL, 10);
        if (v < -40 || v > 125) { send_line("ERR range\n"); return; }
        app_ctrl_set_t_max_c((int8_t)v);
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "SET KP ")) {
        float f = strtof(line + 7, NULL);
        app_ctrl_set_kp_q16((int32_t)(f * 65536.0f));
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "SET KI ")) {
        float f = strtof(line + 7, NULL);
        app_ctrl_set_ki_q16((int32_t)(f * 65536.0f));
        send_line("OK\n");
        return;
    }
    if (starts_with(line, "ENABLE ")) {
        long v = strtol(line + 7, NULL, 10);
        app_ctrl_set_enabled(v != 0);
        send_line("OK\n");
        return;
    }
    if (strcmp(line, "SAVE") == 0) {
        led_cfg_t cfg;
        app_ctrl_fill_cfg(&cfg);
        if (util_nvs_save(&cfg) == ESP_OK) send_line("OK\n");
        else                                send_line("ERR nvs\n");
        return;
    }
    if (strcmp(line, "GET CFG") == 0) {
        dump_cfg();
        return;
    }
    if (strcmp(line, "FAULT CLR") == 0) {
        app_ctrl_clr_fault(FAULT_OVERTEMP);
        send_line("OK\n");
        return;
    }

    ESP_LOGW(TAG, "unknown command: %s", line);
    send_line("ERR unknown\n");
}
