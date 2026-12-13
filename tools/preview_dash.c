#include "paint.h"
#include "cues.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

// Feed simulated controls to the firmware game logic (25 ms per frame).
static uint16_t screen[SCENE_W*SCENE_H];
int main(int argc, char **argv) {
    int frames=argc>1 ? atoi(argv[1]) : 920;
    FILE *audio=argc>2 ? fopen(argv[2],"wb") : NULL;
    if (argc>2 && !audio) return 1;
    cues_t cues={0};
    sfx_mixer_t mixer;
    sfx_init(&mixer);
    game_t g;
    game_init(&g,5839,0);
    game_sensor(&g,true);
    for (int n=0;n<frames;++n) {
        if (n==45) game_press(&g,KEY_OK);
        if (n==55) game_calibrated(&g);
        if (g.phase==RACING) {
            row_t *r=&g.track[g.track[0].passed ? 1:0];
            int kind=r->kind[r->route+1];
            if (g.meters<98) {
                if (r->z<g.speed*8/5) game_steer(&g,r->route);
                if (r->z<=g.speed/2 && !g.jump_ms && !g.slide_ms && (kind==LOW || kind==HIGH))
                    game_press(&g,kind==HIGH ? KEY_DOWN:KEY_UP);
            } else {
                for (int j=0;j<3;++j) if (r->kind[j]==COLUMN) game_steer(&g,j-1);
            }
        }
        if (audio) {
            int16_t pcm[SFX_RATE/40];
            unsigned flags=cues_update(&cues,&g);
            if (flags) fprintf(stderr,"frame %d audio=%x\n",n,flags);
            cues_play(&mixer,flags);
            sfx_render(&mixer,pcm,SFX_RATE/40);
            if (fwrite(pcm,sizeof(pcm),1,audio)!=1) return 1;
        }
        scene_t s;
        scene_prepare(&s,&g,80);
        assert(s.count<DRAW_LIMIT);
        scene_draw(&s,screen,0,SCENE_H);
        if (n%20==0) fprintf(stderr,"%d: phase=%d d=%u x=%d jump=%d slide=%d coins=%u\n",n,
                g.phase,g.meters,g.lane,g.jump_ms,g.slide_ms,g.coins);
        if (fwrite(screen,sizeof(screen),1,stdout)!=1) return 1;
        game_advance(&g,25);
    }
    return audio && fclose(audio)!=0 ? 1:0;
}
