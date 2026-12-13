#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SFX_RATE = 16000, SFX_VOICES = 4 };
typedef enum {
    SFX_TICK, SFX_GO, SFX_COIN, SFX_JUMP, SFX_SLIDE,
    SFX_SHIELD, SFX_BLOCK, SFX_HIT, SFX_RECORD, SFX_PAUSE, SFX_COUNT
} sfx_id_t;

struct sfx_note;
typedef struct {
    const struct sfx_note *note;
    uint32_t phase, step, noise, partial;
    int32_t sweep, gain, decay, wind;
    int16_t last, tail;
    uint16_t samples, index;
    uint8_t priority;
} sfx_voice_t;

typedef struct {
    sfx_voice_t voice[SFX_VOICES];
    unsigned coin;
} sfx_mixer_t;

// All mixer calls belong to one audio task. Render is signed 16-bit mono.
// Adjacent coin pickups cycle through four notes. GO resets the sequence.
void sfx_init(sfx_mixer_t *m);
void sfx_play(sfx_mixer_t *m, sfx_id_t id);
void sfx_render(sfx_mixer_t *m, int16_t *dst, size_t n);
bool sfx_active(const sfx_mixer_t *m);
