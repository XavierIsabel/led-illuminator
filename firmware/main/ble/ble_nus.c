#include "ble_nus.h"
#include "app_cfg.h"
#include "app_ctrl.h"
#include "drv_lsm6dso.h"

#include "nvs_flash.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string.h>
#include <stdio.h>

#define TAG "BLE"

/* --- Nordic UART Service UUIDs (128-bit, LSB-first) --- */
/* Service: 6E400001-B5A3-F393-E0A9-E50E24DCCA9E */
static const ble_uuid128_t NUS_SVC_UUID = BLE_UUID128_INIT(
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
    0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E);
/* RX (write, central→peripheral): 6E400002-... */
static const ble_uuid128_t NUS_RX_UUID = BLE_UUID128_INIT(
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
    0x93, 0xF3, 0xA3, 0xB5, 0x02, 0x00, 0x40, 0x6E);
/* TX (notify, peripheral→central): 6E400003-... */
static const ble_uuid128_t NUS_TX_UUID = BLE_UUID128_INIT(
    0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
    0x93, 0xF3, 0xA3, 0xB5, 0x03, 0x00, 0x40, 0x6E);

static uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_tx_val_handle = 0;
static bool     s_notify_enabled = false;
static uint8_t  s_addr_type;

static ble_cmd_cb_t s_cmd_cb;
static ringbuf_t   *s_imu_rb;

/* RX line buffer (accumulated across writes until newline). */
#define RX_LINE_MAX 128
static char s_rx_line[RX_LINE_MAX];
static size_t s_rx_len;

static void start_advertising(void);

/* ---- GATT access callback for NUS_RX (write) ---- */
static int nus_rx_access(uint16_t conn, uint16_t attr,
                         struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn; (void)attr; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;

    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    uint8_t tmp[RX_LINE_MAX];
    if (len > sizeof tmp) len = sizeof tmp;
    uint16_t copied = 0;
    ble_hs_mbuf_to_flat(ctxt->om, tmp, len, &copied);

    for (uint16_t i = 0; i < copied; ++i) {
        char c = (char)tmp[i];
        if (c == '\r') continue;
        if (c == '\n') {
            s_rx_line[s_rx_len] = '\0';
            if (s_rx_len > 0 && s_cmd_cb) s_cmd_cb(s_rx_line);
            s_rx_len = 0;
        } else if (s_rx_len < RX_LINE_MAX - 1) {
            s_rx_line[s_rx_len++] = c;
        } else {
            s_rx_len = 0;   /* overflow; drop line */
        }
    }
    return 0;
}

/* TX access: only notified, no read/write path. */
static int nus_tx_access(uint16_t conn, uint16_t attr,
                         struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn; (void)attr; (void)ctxt; (void)arg;
    return 0;
}

static const struct ble_gatt_chr_def s_nus_chrs[] = {
    {
        .uuid      = &NUS_RX_UUID.u,
        .access_cb = nus_rx_access,
        .flags     = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
    },
    {
        .uuid      = &NUS_TX_UUID.u,
        .access_cb = nus_tx_access,
        .flags     = BLE_GATT_CHR_F_NOTIFY,
        .val_handle = &s_tx_val_handle,
    },
    { 0 }
};

static const struct ble_gatt_svc_def s_gatt_svcs[] = {
    {
        .type            = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid            = &NUS_SVC_UUID.u,
        .characteristics = s_nus_chrs,
    },
    { 0 }
};

/* ---- GAP event handling ---- */
static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            s_conn_handle = event->connect.conn_handle;
            ESP_LOGI(TAG, "connected; handle=%u", s_conn_handle);
        } else {
            ESP_LOGW(TAG, "connect failed (%d)", event->connect.status);
            start_advertising();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "disconnected (reason=%d)", event->disconnect.reason);
        s_conn_handle    = BLE_HS_CONN_HANDLE_NONE;
        s_notify_enabled = false;
        start_advertising();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == s_tx_val_handle) {
            s_notify_enabled = event->subscribe.cur_notify;
            ESP_LOGI(TAG, "TX subscribe=%d", s_notify_enabled);
        }
        break;
    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(TAG, "MTU updated: %u", event->mtu.value);
        break;
    default:
        break;
    }
    return 0;
}

static void start_advertising(void)
{
    struct ble_hs_adv_fields fields = {0};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name  = (uint8_t *)CFG_BLE_DEVICE_NAME;
    fields.name_len         = strlen(CFG_BLE_DEVICE_NAME);
    fields.name_is_complete = 1;
    fields.uuids128         = (ble_uuid128_t *)&NUS_SVC_UUID;
    fields.num_uuids128     = 1;
    fields.uuids128_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc) { ESP_LOGE(TAG, "adv_set_fields rc=%d", rc); return; }

    struct ble_gap_adv_params p = {0};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    rc = ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
    if (rc) ESP_LOGE(TAG, "adv_start rc=%d", rc);
    else    ESP_LOGI(TAG, "advertising as \"%s\"", CFG_BLE_DEVICE_NAME);
}

static void on_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &s_addr_type);
    if (rc) { ESP_LOGE(TAG, "addr infer rc=%d", rc); return; }
    start_advertising();
}

static void on_reset(int reason) { ESP_LOGW(TAG, "nimble reset (reason=%d)", reason); }

static void nimble_host_task(void *arg) { (void)arg; nimble_port_run(); nimble_port_freertos_deinit(); }

/* ---- TX task ---- */
bool ble_nus_is_connected(void)
{
    return s_conn_handle != BLE_HS_CONN_HANDLE_NONE && s_notify_enabled;
}

bool ble_nus_send(const char *buf, size_t len)
{
    if (!ble_nus_is_connected()) return false;
    struct os_mbuf *om = ble_hs_mbuf_from_flat(buf, len);
    if (!om) return false;
    int rc = ble_gatts_notify_custom(s_conn_handle, s_tx_val_handle, om);
    return rc == 0;
}

static void task_ble_tx(void *arg)
{
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(1000 / CFG_RATE_BLE_SUMMARY_HZ);
    TickType_t next = xTaskGetTickCount();
    char line[96];

    for (;;) {
        vTaskDelayUntil(&next, period);

        /* Drain up to N IMU samples per tick (10 Hz tick * ~11 samples/tick at 104 Hz). */
        imu_sample_t s;
        int drained = 0;
        while (drained < 32 && ringbuf_pop(s_imu_rb, &s)) {
            int n = snprintf(line, sizeof line,
                             "I,%u,%d,%d,%d,%d,%d,%d\n",
                             (unsigned)s.t_ms,
                             s.ax, s.ay, s.az, s.gx, s.gy, s.gz);
            if (n > 0) ble_nus_send(line, (size_t)n);
            drained++;
        }

        /* Summary frame */
        app_telem_t t;
        app_ctrl_snapshot(&t);
        int n = snprintf(line, sizeof line,
                         "T,%u,%d,%u,%u,%u,%d,%u\n",
                         (unsigned)(xTaskGetTickCount() * portTICK_PERIOD_MS),
                         (int)(t.t_c * 100),
                         (unsigned)t.als_mv,
                         (unsigned)t.dim,
                         (unsigned)t.fb,
                         (int)((t.throttle_q16 * 100) >> 16),
                         (unsigned)t.fault);
        if (n > 0) ble_nus_send(line, (size_t)n);
    }
}

/* ---- Entry ---- */
void ble_nus_start(ringbuf_t *imu_rb, ble_cmd_cb_t cmd_cb)
{
    s_imu_rb = imu_rb;
    s_cmd_cb = cmd_cb;

    /* nimble_port_init() returns int (0 on success). Cast for ESP_ERROR_CHECK. */
    if (nimble_port_init() != 0) {
        ESP_LOGE(TAG, "nimble_port_init failed");
        return;
    }

    ble_hs_cfg.sync_cb  = on_sync;
    ble_hs_cfg.reset_cb = on_reset;

    ble_svc_gap_init();
    ble_svc_gatt_init();

    int rc = ble_gatts_count_cfg(s_gatt_svcs);
    if (rc) { ESP_LOGE(TAG, "gatts_count_cfg rc=%d", rc); return; }
    rc = ble_gatts_add_svcs(s_gatt_svcs);
    if (rc) { ESP_LOGE(TAG, "gatts_add_svcs rc=%d", rc); return; }

    rc = ble_svc_gap_device_name_set(CFG_BLE_DEVICE_NAME);
    if (rc) { ESP_LOGE(TAG, "gap_device_name_set rc=%d", rc); return; }

    nimble_port_freertos_init(nimble_host_task);

    xTaskCreatePinnedToCore(task_ble_tx, "ble_tx",
                            CFG_TASK_STACK_BLE_TX, NULL,
                            CFG_TASK_PRIO_BLE_TX, NULL, tskNO_AFFINITY);
}
