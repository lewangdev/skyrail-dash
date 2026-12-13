#pragma once
#include <stdbool.h>
#include <stdint.h>

// A probe only verifies register access. Keep link health separate from the
// neutral-grip calibration, which belongs to an individual countdown.
typedef struct {
    uint32_t last_ms;
    unsigned streak;
    bool online;
} motion_link_t;

static inline void motion_begin(motion_link_t *l, uint32_t now) {
    *l=(motion_link_t){.last_ms=now};
}

static inline bool motion_gravity(const int16_t a[3]) {
    uint32_t norm=0;
    for (int i=0;i<3;++i) norm+=(uint32_t)((int)a[i]*a[i]);
    return norm>=6800u*6800u && norm<=9600u*9600u;
}

// Expiry means the caller should stop steering and try the device again.
// Do not reboot the bus when a valid, time-stamped sample is simply a jolt.
static inline bool motion_expired(motion_link_t *l, uint32_t now,
                                  bool fresh, bool plausible) {
    unsigned gap=now-l->last_ms;
    if (fresh) {
        l->last_ms=now;
        if (!l->online) {
            if (gap>80 || !plausible) l->streak=0;
            if (plausible && ++l->streak>=3) l->online=true;
        }
        return false;
    }
    l->streak=0;
    if (gap<500) return false;
    l->online=false;
    return true;
}
