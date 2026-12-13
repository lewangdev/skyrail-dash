#pragma once

#include <stdint.h>
#include "esp_err.h"

// Call both functions from one worker task after shared I2C startup.
// Init identifies and configures the optional QMI8658A. The caller must
// validate consecutive fresh samples before advertising live motion input.
// Call again to recover after sustained errors. No IMU: ESP_ERR_NOT_FOUND.
esp_err_t bsp_motion_init(void);

typedef struct {
    unsigned fresh, stale, crossed, torn, invalid, io;
} bsp_motion_stats_t;

// Lifetime counters. Read on the same task as the driver.
bsp_motion_stats_t bsp_motion_stats(void);

// Synchronous, bounded I2C reads. Outputs change only on success.
// Motion board axes (screen right, top, outward) = (sensor Y, X, -Z).
// Signed acceleration: 8192 counts/g (±4 g). Gyro disabled, output zeroed.
// ESP_ERR_NOT_FINISHED means skip this sample and poll again next tick.
esp_err_t bsp_motion_read(int16_t accel[3], int16_t gyro[3]);
