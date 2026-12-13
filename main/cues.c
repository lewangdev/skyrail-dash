#include "cues.h"

#define SOUND(id) (1u << (id))
unsigned cues_update(cues_t *prev, const game_t *g) {
    bool counting=g->phase==READY && (!g->motion || g->calibrated);
    unsigned beat=counting ? g->phase_ms/500+1 : 0;
    unsigned flags=0;
    if (beat && beat!=prev->beat) flags|=SOUND(SFX_TICK);
    if (g->phase==RACING) {
        if (prev->phase==READY) flags|=SOUND(SFX_GO);
        if (g->jump_ms && !prev->jumping) flags|=SOUND(SFX_JUMP);
        if (g->slide_ms && !prev->sliding) flags|=SOUND(SFX_SLIDE);
        if (g->flash_ms && !prev->blocked) flags|=SOUND(SFX_BLOCK);
        if (g->shield && !prev->shield) flags|=SOUND(SFX_SHIELD);
        else if (g->coins>prev->coins) flags|=SOUND(SFX_COIN);
    }
    if (g->phase!=prev->phase) {
        if (g->phase==PAUSED) flags|=SOUND(SFX_PAUSE);
        if (g->phase==IMPACT) flags|=SOUND(SFX_HIT);
        if (g->phase==RESULTS && g->personal_best) flags|=SOUND(SFX_RECORD);
    }
    if (g->muted) flags=prev->muted ? 0 : CUE_STOP;
    else if (prev->muted) flags|=SOUND(SFX_TICK);
    *prev=(cues_t){g->phase,beat,g->coins,g->muted,g->jump_ms>0,g->slide_ms>0,
                   g->shield,g->flash_ms>0};
    return flags;
}

void cues_play(sfx_mixer_t *mixer, unsigned events) {
    if (events & CUE_STOP) sfx_init(mixer);
    for (unsigned id=0;id<SFX_COUNT;++id)
        if (events & SOUND(id)) sfx_play(mixer,(sfx_id_t)id);
}
