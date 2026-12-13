#include "tilt.h"
#include <assert.h>
#include <stdio.h>

typedef struct {
    tilt_t tilt;
    uint32_t now;
} trace_t;

// Real native sensor signs for a face-up board and an upright board.
// Positive bank lowers the right side as viewed by the player.
static int sample_after(trace_t *s, unsigned ms, int bank, int rate, int upright)
{
    int vertical = bank >= 3000 || bank <= -3000 ? 7550 : 8120;
    int16_t a[3] = {upright ? vertical : 0, -bank, upright ? 0 : -vertical};
    int16_t w[3] = {upright ? 0 : rate * 64, 0, upright ? rate * 64 : 0};
    s->now += ms;
    return tilt_sample(&s->tilt, s->now, a, w);
}

static int sample(trace_t *s, int bank, int rate, int upright)
{
    return sample_after(s, 16, bank, rate, upright);
}

static void calibrate(trace_t *s, int bank, int upright)
{
    tilt_reset(&s->tilt);
    assert(!tilt_ready(&s->tilt));
    for (int i = 0; i < 15; ++i) {
        assert(sample(s, bank + ((i & 1) ? 70 : -70), 0, upright) == 0);
        assert(tilt_ready(&s->tilt) == (i == 14));
    }
}

static void test_button_press_and_settling(void)
{
    trace_t s = {0};
    // A tilted start while pressing OK cannot latch a false center.
    for (int i = 0; i < 7; ++i) assert(sample(&s, 2750, 0, 0) == 0);
    assert(!tilt_ready(&s.tilt));
    for (int i = 0; i < 16; ++i) {
        int bank = i == 9 ? 3100 : -550;
        assert(sample(&s, bank, 0, 0) == 0);
        assert(tilt_ready(&s.tilt) == (i == 15));
    }
    assert(s.tilt.center == -550);
    // A single short press disturbance within the range is trimmed.
    tilt_reset(&s.tilt);
    for (int i = 0; i < 15; ++i)
        assert(sample(&s, i == 5 ? -610 : 0, 0, 1) == 0);
    assert(tilt_ready(&s.tilt) && s.tilt.center == 0);

    // Fast polling and duplicate timestamps cannot make a short burst ready.
    const int16_t level[] = {0, 0, -8192}, still[] = {0, 0, 0};
    tilt_reset(&s.tilt);
    for (int i = 0; i < 224; ++i) {
        assert(tilt_sample(&s.tilt, ++s.now, level, still) == 0);
        assert(tilt_sample(&s.tilt, s.now, level, still) == 0);
        assert(!tilt_ready(&s.tilt));
    }
    assert(tilt_sample(&s.tilt, ++s.now, level, still) == 0);
    assert(tilt_ready(&s.tilt));
    tilt_reset(&s.tilt);
    for (int i = 0; i < 12; ++i) sample(&s, 0, 0, 0);
    s.now += 100;
    for (int i = 0; i < 14; ++i) sample(&s, 0, 0, 0);
    assert(!tilt_ready(&s.tilt));
    sample(&s, 0, 0, 0);
    assert(tilt_ready(&s.tilt));

    // Reject periodic rocking even when the gyro is unavailable.
    tilt_reset(&s.tilt);
    for (int i = 0; i < 100; ++i) {
        assert(sample(&s, (i & 1) ? 2300 : -2300, 0, 0) == 0);
        assert(!tilt_ready(&s.tilt));
    }
    for (int i = 0; i < 16; ++i) sample(&s, 0, 0, 0);
    assert(tilt_ready(&s.tilt) && s.tilt.center == 0);
}

static void test_gravity_only(void)
{
    // No gyro. A sustained gesture should be detected within 60 ms even
    // on uneven sampling intervals. Continue to reject isolated taps.
    for (int sign = -1; sign <= 1; sign += 2) {
        trace_t s = {.now = 500};
        calibrate(&s, 0, 0);
        for (int i = 0; i < 5; ++i)
            sample_after(&s, 12, sign * 2550, 0, 0);
        assert(s.tilt.lane == sign);
        assert(sample(&s, -sign * 3600, 0, 0) == sign);
        for (int i = 0; i < 6; ++i)
            assert(sample(&s, sign * 2550, 0, 0) == sign);
        for (int i = 0; i < 4; ++i)
            sample_after(&s, (i & 1) ? 13 : 16, 0, 0, 0);
        assert(s.tilt.lane == 0);
        for (int i = 0; i < 3; ++i)
            sample(&s, -sign * 2550, 0, 0);
        assert(s.tilt.lane == -sign);
    }
}

static void test_lane_transitions(void)
{
    for (int upright = 0; upright <= 1; ++upright) {
        for (int sign = -1; sign <= 1; sign += 2) {
            trace_t s = {0};
            calibrate(&s, 0, upright);
            for (int i = 0; i < 3; ++i) sample(&s, sign * 2550, sign * 90, upright);
            assert(s.tilt.lane == sign);
            for (int i = 0; i < 3000; ++i)
                assert(sample(&s, sign * 2800 + i % 101, 5, upright) == sign);
            // Between 6 and 12 degrees the existing lane must stick.
            for (int i = 0; i < 32; ++i)
                assert(sample(&s, sign * 1200, 0, upright) == sign);
            for (int i = 0; i < 4; ++i) sample(&s, 0, -sign * 90, upright);
            assert(s.tilt.lane == 0);
            for (int i = 0; i < 32; ++i)
                assert(sample(&s, sign * 1320, 0, upright) == 0);
            // A sustained side lean also works without any gyro input.
            for (int i = 0; i < 6; ++i) sample(&s, sign * 2550, 0, upright);
            assert(s.tilt.lane == sign);
            for (int i = 0; i < 6; ++i) sample(&s, -sign * 2600, -sign * 155, upright);
            assert(s.tilt.lane == -sign);
        }
    }
}

static void test_grip_and_gaps(void)
{
    trace_t s = {.now = UINT32_MAX - 90};
    // Cross the millisecond rollover while preparing an inclined grip.
    calibrate(&s, 2000, 0);
    for (int i = 0; i < 10; ++i) assert(sample(&s, 2000, 0, 1) == 0);
    for (int i = 0; i < 5; ++i) sample(&s, 4400, 0, 1);
    assert(s.tilt.lane == 1);
    s.now += 60;
    assert(sample(&s, 4400, 0, 1) == 1);
    s.now += 300;
    assert(sample(&s, 4400, 0, 1) == 0);
    for (int i = 0; i < 5; ++i) sample(&s, 4400, 0, 1);
    assert(s.tilt.lane == 1);
    // Returning to the prior neutral grip still works after the gap.
    for (int i = 0; i < 6; ++i) sample(&s, 2000, 0, 1);
    assert(s.tilt.lane == 0);
    for (int i = 0; i < 6; ++i) sample(&s, -400, 0, 1);
    assert(s.tilt.lane == -1);
    calibrate(&s, -2200, 1);
    for (int i = 0; i < 30; ++i) assert(sample(&s, -2200, 0, 1) == 0);
}

static void test_shakes_and_bad_samples(void)
{
    trace_t s = {0};
    const int16_t free_fall[3] = {0};
    const int16_t extremes[] = {INT16_MIN,INT16_MAX,INT16_MIN};
    const int16_t level[] = {0,0,-8192};
    for (int i = 0; i < 10; ++i) {
        assert(tilt_sample(&s.tilt, s.now += 16, extremes, extremes) == 0);
        assert(tilt_sample(&s.tilt, s.now += 16, free_fall, free_fall) == 0);
        assert(tilt_sample(&s.tilt, s.now += 16, level, extremes) == 0);
        assert(sample(&s, 2400, 240, 0) == 0);
    }
    assert(!tilt_ready(&s.tilt));
    for (int i = 0; i < 15; ++i) assert(sample(&s, 0, 0, 0) == 0);
    assert(tilt_ready(&s.tilt));
    for (int i = 0; i < 80; ++i) {
        int sign = (i & 1) ? -1 : 1;
        assert(sample(&s, sign * 3600, sign * 200, 0) == 0);
    }
    for (int i = 0; i < 30; ++i) assert(sample(&s, 0, 0, 0) == 0);
    const int16_t spike[] = {0,-8192,0};
    assert(tilt_sample(&s.tilt, s.now += 16, spike, free_fall) == 0);
    for (int i = 0; i < 12; ++i) {
        // Duplicate timestamps must not count as confirmation.
        assert(tilt_sample(&s.tilt, s.now, spike, free_fall) == 0);
        assert(sample(&s, 0, 0, 0) == 0);
    }
    for (int i = 0; i < 8; ++i) sample(&s, 3000, 0, 1);
    assert(s.tilt.lane == 1);
    assert(tilt_sample(&s.tilt, s.now += 16, extremes, extremes) == 1);
    assert(tilt_sample(&s.tilt, s.now += 200, level, extremes) == 0);
    for (int i = 0; i < 8; ++i) sample(&s, -3000, 0, 1);
    assert(s.tilt.lane == -1);
}

int main(void)
{
    test_button_press_and_settling();
    test_gravity_only();
    test_lane_transitions();
    test_grip_and_gaps();
    test_shakes_and_bad_samples();
    puts("Tilt steering, hysteresis, direction and dropout: PASS");
    return 0;
}
