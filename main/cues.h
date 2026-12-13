#pragma once
#include "game.h"
#include "sfx.h"

// Frame edges only. No audio in the simulation or input callbacks.
typedef struct {
    phase_t phase;
    unsigned beat;
    uint32_t coins;
    bool muted, jumping, sliding, shield, blocked;
} cues_t;

enum { CUE_STOP = 1u << SFX_COUNT };
unsigned cues_update(cues_t *prev, const game_t *g);
void cues_play(sfx_mixer_t *mixer, unsigned events);
