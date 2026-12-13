// Standalone listening test using the same oscillator and voices as the device.
#include "sfx.h"
#include <stdio.h>
#include <stdlib.h>

static sfx_mixer_t mixer;
static void trigger(sfx_id_t id, int ms) {
    sfx_play(&mixer,id);
    int16_t pcm[SFX_RATE/1000];
    for (int i=0;i<ms;++i) {
        sfx_render(&mixer,pcm,SFX_RATE/1000);
        if (fwrite(pcm,sizeof(pcm),1,stdout)!=1) exit(1);
    }
}

int main(void) {
    sfx_init(&mixer);
    for (int i=0;i<3;++i) trigger(SFX_TICK,500);
    trigger(SFX_GO,515);
    for (int i=0;i<4;++i) trigger(SFX_COIN,200);
    trigger(SFX_JUMP,430);
    trigger(SFX_SLIDE,440);
    for (int i=0;i<3;++i) trigger(SFX_COIN,160);
    trigger(SFX_SHIELD,580);
    trigger(SFX_BLOCK,520);
    trigger(SFX_PAUSE,465);
    trigger(SFX_JUMP,330);
    trigger(SFX_HIT,880);
    trigger(SFX_RECORD,920);
    return 0;
}
