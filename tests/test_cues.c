#include <assert.h>
#include <stdio.h>
#include "cues.h"

#define SOUND(id) (1u << (id))
static void step(game_t *g,unsigned ms) {
    while (ms>100) {
        game_advance(g,100);
        ms-=100;
    }
    game_advance(g,ms);
}

static void hold_up(game_t *g) {
    game_press(g,UP_PRESSED);
    game_press(g,UP_HELD);
    game_press(g,UP_RELEASED);
}

int main(void) {
    game_t g;
    cues_t prev={0};
    game_init(&g,803,0);
    game_sensor(&g,true);
    assert(!cues_update(&prev,&g));
    hold_up(&g);
    assert(g.motion && g.muted && !g.chosen);
    assert(cues_update(&prev,&g)==CUE_STOP);
    game_press(&g,KEY_OK);
    game_calibrated(&g);
    assert(!cues_update(&prev,&g));
    assert(g.muted);
    step(&g,1500);
    assert(!cues_update(&prev,&g));
    game_press(&g,KEY_OK);
    assert(!cues_update(&prev,&g));
    hold_up(&g);
    assert(!g.muted && g.motion);
    assert(cues_update(&prev,&g)==SOUND(SFX_TICK));
    game_press(&g,UP_PRESSED);
    assert(g.motion);
    game_press(&g,UP_RELEASED);
    assert(!g.motion);
    game_press(&g,KEY_DOWN);
    game_press(&g,KEY_OK);
    assert(!cues_update(&prev,&g)); // Wait for stable grip.
    game_calibrated(&g);
    for(int i=0;i<3;++i) {
        assert(cues_update(&prev,&g)==SOUND(SFX_TICK));
        step(&g,499);
        assert(!cues_update(&prev,&g));
        step(&g,1);
    }
    assert(cues_update(&prev,&g)==SOUND(SFX_GO));
    hold_up(&g);
    assert(!g.muted && g.jump_ms==JUMP_MS);
    assert(cues_update(&prev,&g)==SOUND(SFX_JUMP));
    step(&g,JUMP_MS);
    game_press(&g,KEY_DOWN);
    assert(cues_update(&prev,&g)==SOUND(SFX_SLIDE));
    assert(!cues_update(&prev,&g));
    game_press(&g,KEY_OK);
    assert(cues_update(&prev,&g)==SOUND(SFX_PAUSE));
    assert(!cues_update(&prev,&g));
    game_press(&g,KEY_OK);
    game_calibrated(&g);
    assert(cues_update(&prev,&g)==SOUND(SFX_TICK));
    step(&g,1500);
    assert(cues_update(&prev,&g)==SOUND(SFX_GO));
    ++g.coins;
    assert(cues_update(&prev,&g)==SOUND(SFX_COIN));
    assert(!cues_update(&prev,&g));
    g.shield=true; ++g.coins;
    assert(cues_update(&prev,&g)==SOUND(SFX_SHIELD));
    g.shield=false; g.flash_ms=620;
    assert(cues_update(&prev,&g)==SOUND(SFX_BLOCK));
    assert(!cues_update(&prev,&g));
    g.phase=IMPACT;
    assert(cues_update(&prev,&g)==SOUND(SFX_HIT));
    g.phase=RESULTS; g.personal_best=true;
    assert(cues_update(&prev,&g)==SOUND(SFX_RECORD));
    assert(!cues_update(&prev,&g));
    hold_up(&g);
    game_press(&g,KEY_OK);
    assert(g.muted);
    assert(cues_update(&prev,&g)==CUE_STOP);
    sfx_mixer_t mix;
    sfx_init(&mix);
    cues_play(&mix,SOUND(SFX_JUMP)|SOUND(SFX_COIN));
    assert(sfx_active(&mix));
    cues_play(&mix,CUE_STOP);
    assert(!sfx_active(&mix));
    puts("Gameplay audio: transitions, countdown, retry, hold vs tap, mute PASS");
}
