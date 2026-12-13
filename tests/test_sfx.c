#include "sfx.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int16_t full[SFX_RATE], chunks[SFX_RATE];
static uint32_t signature(const int16_t *x, size_t n)
{
    uint32_t tag = 2166136261u;
    for (size_t j = 0; j < n; ++j) tag = (tag ^ (uint16_t)x[j]) * 16777619u;
    return tag;
}

static void check_cues(void)
{
    uint32_t tags[SFX_COUNT];
    for (int id = 0; id < SFX_COUNT; ++id) {
        sfx_mixer_t a, b;
        sfx_init(&a);
        assert(!sfx_active(&a));
        sfx_play(&a, (sfx_id_t)id);
        assert(sfx_active(&a));
        b = a;
        sfx_render(&a, full, SFX_RATE);
        int pos = 0;
        while (pos < SFX_RATE) {
            int n = (pos % 237) + 1;
            if (n > SFX_RATE - pos) n = SFX_RATE - pos;
            sfx_render(&b, chunks + pos, n);
            pos += n;
        }
        assert(!sfx_active(&a) && !sfx_active(&b));
        assert(!memcmp(full, chunks, sizeof(full)));
        assert(!full[0]);
        int last = 0, peak = 0;
        long long energy = 0;
        for (int i = 0; i < SFX_RATE; ++i) {
            int x = full[i];
            if (x) last = i;
            if (abs(x) > peak) peak = abs(x);
            energy += (long long)x * x;
        }
        assert(last > 700 && last < SFX_RATE * 3 / 4);
        assert(abs(full[last]) < 24);
        assert(peak > 1200 && peak < 16000);
        assert(energy / (last + 1) > 400 * 400);
        tags[id] = signature(full, SFX_RATE);
        for (int i = 0; i < id; ++i) assert(tags[id] != tags[i]);
    }
}

static void check_coins(void)
{
    sfx_mixer_t m;
    sfx_init(&m);
    uint32_t coins[4];
    for (int i = 0; i < 5; ++i) {
        sfx_play(&m, SFX_COIN);
        sfx_render(&m, full, 2800);
        uint32_t h = signature(full, 2800);
        if (i == 4) { assert(h == coins[0]); break; }
        for (int j = 0; j < i; ++j) assert(h != coins[j]);
        coins[i] = h;
    }
    sfx_play(&m, SFX_GO);
    sfx_render(&m, chunks, SFX_RATE);
    sfx_play(&m, SFX_COIN);
    sfx_render(&m, full, 2800);
    assert(signature(full, 2800) == coins[0]);
}

static void check_overlap(void)
{
    sfx_mixer_t m;
    sfx_init(&m);
    sfx_play(&m, (sfx_id_t)-1);
    sfx_play(&m, SFX_COUNT);
    assert(!sfx_active(&m));
    for (int i = 0; i < SFX_VOICES; ++i) sfx_play(&m, SFX_JUMP);
    sfx_render(&m, full, 163);
    int prev = full[162];
    sfx_play(&m, SFX_HIT);
    sfx_render(&m, full, 1);
    sfx_mixer_t single;
    sfx_init(&single);
    sfx_play(&single, SFX_JUMP);
    sfx_render(&single, chunks, 164);
    assert(full[0] == prev + (SFX_VOICES - 1) * (chunks[163] - chunks[162]));
    for (int k = 0; k < 2000; ++k) {
        sfx_play(&m, (sfx_id_t)((k * 7) % SFX_COUNT));
        size_t n = 13 + k % 177;
        sfx_render(&m, chunks, n);
        for (size_t j = 0; j < n; ++j) assert(abs(chunks[j]) <= 30400);
    }
    sfx_render(&m, chunks, SFX_RATE);
    assert(!sfx_active(&m));
    sfx_render(&m, full, SFX_RATE);
    for (int j = 0; j < SFX_RATE; ++j) assert(full[j] == 0);
}

int main(void)
{
    check_cues();
    check_coins();
    check_overlap();
    printf("Audio: %d cues, four coin pitches, seamless blocks, overlap and silence PASS (%zu B)\n",
           SFX_COUNT, sizeof(sfx_mixer_t));
    return 0;
}
