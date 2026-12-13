#include "tilt.h"

enum {
    G = 8192, DPS = 64, STALE_MS = 160,
    WINDOW_MS = 224, MIN_SAMPLES = 8, MAX_GAP_MS = 80, MAX_SPREAD = 700,
    // Sine of approximately 12 and 6 degrees, in accelerometer counts.
    ENTER = 1700, EXIT = 860
};

void tilt_reset(tilt_t *t)
{
    *t = (tilt_t){0};
}

bool tilt_ready(const tilt_t *t)
{
    return t->ready;
}

// The first few readings can reflect the OK press rather than the grip.
// Require steady gravity across a time window, even on a very fast bus.
static void settle(tilt_t *t, uint32_t now, int right)
{
    if (t->samples && (right - t->low > MAX_SPREAD || t->high - right > MAX_SPREAD)) {
        // Tolerate one isolated jolt per window. Also reject alternating
        // banks during a shake, even if every other reading looks stable.
        if (!t->skipped) {
            t->skipped = true;
            return;
        }
        t->samples = 0;
    }
    if (!t->samples) {
        t->skipped = false;
        t->window_ms = now;
        t->center = 0;
        t->low = t->high = right;
    }
    if (right < t->low) t->low = right;
    if (right > t->high) t->high = right;
    t->center += right;
    ++t->samples;
    if (t->samples >= MIN_SAMPLES && now - t->window_ms >= WINDOW_MS) {
        // Trim both extremes so a small button tap cannot bias the result.
        t->center = (t->center - t->low - t->high) / (int)(t->samples - 2);
        t->ready = true;
    }
}

static int steer(int current, int x)
{
    if (x >= ENTER || (current == 1 && x > EXIT)) return 1;
    if (x <= -ENTER || (current == -1 && x < -EXIT)) return -1;
    return 0;
}

int tilt_sample(tilt_t *t, uint32_t now, const int16_t a[3], const int16_t w[3])
{
    uint32_t dt = now - t->last_ms;
    if (t->samples && dt == 0) return t->lane;
    if (!t->ready && dt > MAX_GAP_MS) tilt_reset(t);
    if (dt > STALE_MS) {
        // Keep the original grip across a bus outage. Never learn the
        // currently held turn as a new neutral position.
        t->lane = t->pending = t->filtered = 0;
    }

    // The sum of three int16 squares fits uint32_t, even for INT16_MIN.
    uint32_t norm2 = 0;
    int max_rate = 0;
    for (int i = 0; i < 3; ++i) {
        norm2 += (uint32_t)((int)a[i] * a[i]);
        int rate = w[i] < 0 ? -(int)w[i] : w[i];
        if (rate > max_rate) max_rate = rate;
    }
    if (norm2 < 6800u * 6800u || norm2 > 9600u * 9600u || max_rate > 450 * DPS) {
        // Ignore impacts and impossible gravity readings. Discard any
        // unconfirmed transition so noise on either side cannot combine.
        if (!t->ready) tilt_reset(t);
        t->pending = t->lane;
        return t->lane;
    }

    t->last_ms = now;
    // Screen axes are (sensor Y, sensor X, -sensor Z). The accelerometer
    // points up when still, so its Y decreases as the right edge dips.
    int right = -(int)a[1];
    if (!t->ready) {
        if (max_rate > 45 * DPS) tilt_reset(t);
        else settle(t, now, right);
        return 0;
    }

    // Project the gyro onto the bank axis for this grip. A consistent turn
    // gets a faster filter. Absolute gravity, not integrated rates, sets the
    // position, so holding a lane cannot drift toward the center.
    int roll = (int)w[2] * a[0] - (int)w[0] * a[2];
    int x = right - t->center;
    int error = x - t->filtered;
    bool turning = (roll > 45 * DPS * G && error > 0) ||
                   (roll < -45 * DPS * G && error < 0);
    int ms = dt > 32 ? 32 : (int)dt;
    int step = error * ms / (ms + (turning ? 10 : 18));
    int limit = ms * 76;
    t->filtered += step > limit ? limit : step < -limit ? -limit : step;

    // Both instantaneous and filtered readings must agree twice. A single
    // spike, or alternating acceleration during a shake, cannot change lanes.
    int next = steer(t->lane, t->filtered);
    if (next != steer(t->lane, x)) next = t->lane;
    if (next == t->pending) t->lane = next;
    t->pending = next;
    return t->lane;
}
