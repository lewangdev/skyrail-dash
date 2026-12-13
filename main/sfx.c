// Skyrail Dash: small, original pitched cues for the on-board speaker.
#include "sfx.h"

enum { BELL, REED, AIR, DRUM };
enum { ATTACK = 64, PEAK = 7600, ONE = 1 << 24 };
_Static_assert(SFX_RATE == 16000, "phase and timing constants assume 16 kHz");
_Static_assert(PEAK * SFX_VOICES < INT16_MAX, "reserve mixer headroom");

typedef struct sfx_note {
    uint16_t from_hz, to_hz, ms;
    uint8_t color, level;  // percentage of one voice's peak
} note_t;

#define NOTE(f, d, c, l) {f, f, d, c, l}
#define END {0, 0, 0, 0, 0}

static const note_t tick[] = {{802, 784, 84, BELL, 69}, END};
static const note_t start[] = {
    NOTE(784, 65, REED, 85), NOTE(1047, 169, BELL, 92), END
};
static const note_t coins[4][2] = {
    {NOTE(784, 123, BELL, 76), END}, {NOTE(988, 128, BELL, 73), END},
    {NOTE(1175, 132, BELL, 71), END}, {NOTE(1568, 159, BELL, 66), END}
};
static const note_t jump[] = {
    {343, 735, 98, REED, 89}, {742, 945, 72, BELL, 48}, END
};
static const note_t slide[] = {
    {886, 275, 206, AIR, 89}, END
};
static const note_t shield[] = {
    NOTE(659, 57, BELL, 82), NOTE(988, 62, BELL, 80),
    NOTE(1319, 74, BELL, 77), NOTE(1568, 216, BELL, 73), END
};
static const note_t block[] = {
    {425, 210, 66, DRUM, 93}, {1270, 982, 74, BELL, 93},
    {758, 556, 121, BELL, 76}, END
};
static const note_t hit[] = {
    {533, 145, 107, DRUM, 100}, {360, 173, 176, REED, 87}, END
};
static const note_t record[] = {
    NOTE(523, 85, REED, 80), NOTE(659, 82, REED, 82),
    NOTE(784, 119, REED, 86), NOTE(1175, 92, BELL, 83),
    NOTE(1047, 287, BELL, 92), END
};
static const note_t pause_cue[] = {
    NOTE(784, 72, BELL, 65), NOTE(523, 148, BELL, 62), END
};

// One compact countervoice gives major rewards a longer, softer resonance.
static const note_t open_fifth[] = {NOTE(523, 244, BELL, 61), END};
static const note_t shimmer[] = {NOTE(784, 373, BELL, 54), END};
static const note_t fanfare[] = {
    NOTE(392, 166, BELL, 62), NOTE(523, 213, BELL, 63),
    NOTE(659, 271, BELL, 59), END
};

typedef struct {
    const note_t *melody, *harmony;
    uint8_t priority;
} cue_t;
static const cue_t cues[SFX_COUNT] = {
    [SFX_TICK] = {tick, NULL, 1}, [SFX_GO] = {start, open_fifth, 3},
    [SFX_COIN] = {coins[0], NULL, 1}, [SFX_JUMP] = {jump, NULL, 2},
    [SFX_SLIDE] = {slide, NULL, 2}, [SFX_SHIELD] = {shield, shimmer, 3},
    [SFX_BLOCK] = {block, NULL, 3}, [SFX_HIT] = {hit, NULL, 4},
    [SFX_RECORD] = {record, fanfare, 4}, [SFX_PAUSE] = {pause_cue, NULL, 3}
};

void sfx_init(sfx_mixer_t *m)
{
    *m = (sfx_mixer_t){0};
}

static void begin_note(sfx_voice_t *v, const note_t *note, uint8_t priority)
{
    // Q32 cycles, rounded phase increment per Hz. Only note boundaries divide.
    const int per_hz = 268435;
    const int n = note->ms * (SFX_RATE / 1000);
    *v = (sfx_voice_t) {
        .note = note,
        .step = note->from_hz * per_hz,
        .sweep = ((int)note->to_hz - note->from_hz) * per_hz / n,
        .noise = 0x5a1f02bdu,
        .samples = n,
        .gain = ONE,
        .decay = ONE / (n - ATTACK),
        .priority = priority,
        .tail = v->last,
        .last = v->last
    };
}

static void play_line(sfx_mixer_t *m, const note_t *line, uint8_t priority)
{
    sfx_voice_t *slot = NULL;
    for (int i = 0; i < SFX_VOICES; ++i) {
        sfx_voice_t *v = &m->voice[i];
        if (!v->note) { slot = v; break; }
        if (v->priority > priority) continue;
        if (!slot || v->priority < slot->priority ||
            (v->priority == slot->priority && v->gain < slot->gain)) slot = v;
    }
    if (slot) begin_note(slot, line, priority);
}

void sfx_play(sfx_mixer_t *m, sfx_id_t id)
{
    if ((unsigned)id >= SFX_COUNT) return;
    const cue_t *cue = &cues[id];
    if (id == SFX_GO) m->coin = 0;
    const note_t *melody = id == SFX_COIN ? coins[m->coin++ & 3u] : cue->melody;
    play_line(m, melody, cue->priority);
    if (cue->harmony) play_line(m, cue->harmony, 1);
}

// Bipolar parabolic oscillator, peak 16384. Continuous across both half-cycles.
static inline int wave(uint32_t phase)
{
    int x = (int)((phase >> 16) & 32767u);
    int y = (x * (32768 - x)) >> 14;
    return (phase >> 31) ? -y : y;
}

static inline int next_sample(sfx_voice_t *v)
{
    uint32_t p = v->phase;
    v->phase += v->step;
    v->step += (uint32_t)v->sweep;
    int tone = wave(p);
    int env = v->gain >> 10;
    switch (v->note->color) {
        case BELL:
            tone = (3 * tone + wave(v->partial)) / 4;
            v->partial += 2u * v->step + (v->step >> 7);
            env = (env * env) >> 14;
            break;
        case REED:
            tone = (3 * tone - wave(3u * p)) / 4;
            break;
        default: {
            // Low-pass noise for the slide, with a little more pitch on impact.
            uint32_t x = v->noise;
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            v->noise = x;
            v->wind += ((int)(x >> 17) - 16384 - v->wind) / 2;
            tone = v->note->color == AIR ? (tone + 3 * v->wind) / 4
                                         : (3 * tone + v->wind) / 4;
            break;
        }
    }
    int value = ((tone * env) / 16384) * ((PEAK * v->note->level) / 100) / 16384;
    if (v->index < ATTACK) {
        // Bridge a stolen voice smoothly to the replacement's attack.
        value = (value * v->index + v->tail * (ATTACK - v->index)) / ATTACK;
    } else {
        v->gain -= v->decay;
    }
    v->last = (int16_t)value;
    if (++v->index == v->samples) {
        const note_t *next = v->note + 1;
        if (next->ms) begin_note(v, next, v->priority);
        else { v->note = NULL; v->last = 0; }
    }
    return value;
}

void sfx_render(sfx_mixer_t *m, int16_t *dst, size_t n)
{
    for (size_t j = 0; j < n; ++j) dst[j] = 0;
    for (int i = 0; i < SFX_VOICES; ++i) {
        sfx_voice_t *v = &m->voice[i];
        for (size_t j = 0; j < n && v->note; ++j)
            dst[j] = (int16_t)(dst[j] + next_sample(v));
    }
}

bool sfx_active(const sfx_mixer_t *m)
{
    for (int i = 0; i < SFX_VOICES; ++i)
        if (m->voice[i].note) return true;
    return false;
}
