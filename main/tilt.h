#pragma once

#include <stdbool.h>
#include <stdint.h>

// Screen-relative steering state, owned exclusively by the IMU reader.
typedef struct {
    uint32_t last_ms, window_ms;
    int center, filtered;
    int lane, pending;
    int low, high;
    unsigned samples;
    bool ready, skipped;
} tilt_t;

// Reset at the start of a run or on resume. Hold the device in its neutral
// grip until a stable window of roughly a quarter second has been measured.
void tilt_reset(tilt_t *t);
bool tilt_ready(const tilt_t *t);

// Raw XYZ samples from bsp_motion_read(). Returns absolute lane -1, 0, +1
// (left, center, right). Lowering the screen's right edge selects +1.
// Zero gyro readings give accelerometer-only steering. Returns 0 while settling.
int tilt_sample(tilt_t *t, uint32_t now_ms, const int16_t accel[3], const int16_t gyro[3]);
