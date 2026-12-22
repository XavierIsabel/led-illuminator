#pragma once

#include <stddef.h>
#include <stdbool.h>

#include "util_ringbuf.h"

/* Called by ble_proto when a full RX line is assembled. */
typedef void (*ble_cmd_cb_t)(const char *line);

/* Initialize NimBLE stack, register NUS, start advertising.
 * The IMU ringbuf is drained by the internal TX task at 10 Hz summary +
 * batched IMU samples. */
void ble_nus_start(ringbuf_t *imu_rb, ble_cmd_cb_t cmd_cb);

/* TX a line over NUS (newline is NOT appended; caller includes if desired).
 * Safe to call from any task. Returns false if BLE is not connected or
 * notification queue is full. */
bool ble_nus_send(const char *buf, size_t len);

/* True once a central is subscribed to NUS TX notifications. */
bool ble_nus_is_connected(void);
