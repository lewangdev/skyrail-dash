#include "paint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t lcd[SCENE_W*SCENE_H], reference[SCENE_W*SCENE_H], strip[SCENE_W*16];
static scene_t scene[2];

// Status changes must reach the LCD even if the menu is cached.
// The status icon and label must not spill onto the countdown or controls.
static void check_status(game_t before,game_t after,int x0,int y0,int x1,int y1,int minimum) {
    scene_prepare(&scene[0],&before,80);
    scene_prepare(&scene[1],&after,80);
    scene_draw(&scene[0],lcd,0,SCENE_H);
    scene_draw(&scene[1],reference,0,SCENE_H);
    int changed=0;
    for(int y=0;y<SCENE_H;++y) for(int x=0;x<SCENE_W;++x) {
        if(lcd[y*SCENE_W+x]==reference[y*SCENE_W+x]) continue;
        assert(x>=x0 && x<x1 && y>=y0 && y<y1);
        ++changed;
    }
    assert(minimum ? changed>=minimum : changed==0);
    for(int y=0;y<SCENE_H;y+=16) {
        region_t r;
        if(scene_update(&scene[0],&scene[1],strip,y,16,&r))
            memcpy(lcd+y*SCENE_W,strip,sizeof(strip));
    }
    assert(!memcmp(lcd,reference,sizeof(lcd)));
}

static void test_status(void) {
    game_t a;
    game_init(&a,11,0);
    a.phase=READY;
    a.sensor=a.motion=true;
    game_t b=a;
    b.calibrated=true;
    check_status(a,b,67,54,144,70,101);
    a.motion=b.motion=false;
    check_status(a,b,0,0,0,0,0);
    a.phase=PAUSED;
    a.sensor=false;
    b=a;
    b.motion_lost=true;
    check_status(a,b,57,143,183,158,101);

    // Only the speaker pixels change. Both of its 16-row strips must refresh.
    for(int phase=TITLE;phase<=RESULTS;++phase) {
        a.phase=(phase_t)phase;
        b=a;
        b.muted=true;
        bool menu=phase==TITLE || phase==PAUSED || phase==RESULTS;
        check_status(a,b,46,13,58,23,menu ? 40 : 0);
        check_status(b,a,46,13,58,23,menu ? 40 : 0);
        if (menu) {
            for(int y=32;y<SCENE_H;y+=16) {
                region_t r;
                bool change=scene_update(&scene[0],&scene[1],strip,y,16,&r);
                if(phase!=TITLE || y+16<=74) assert(!change);
            }
        }
    }
}

int main(int argc,char **argv) {
    test_status();
    int frames=argc>1 && !strcmp(argv[1],"--stress") ? 7000:1400;
    const scene_t *prev=NULL;
    int max_commands=0;
    int counts[6]={0};
    game_t g;
    game_init(&g,11,0);
    for(int n=0;n<frames;++n) {
        if (n==8) game_sensor(&g,true);
        if ((g.phase==TITLE && n>=40) || (g.phase==RESULTS && g.phase_ms>700)) {
            if (g.phase==RESULTS) game_press(&g,KEY_UP);
            game_press(&g,KEY_OK);
        } else if (g.phase==RACING) {
            if (n%431==146) game_press(&g,HOLD_OK);
            row_t *r=&g.track[g.track[0].passed?1:0];
            if (g.meters<130) {
                if(g.motion) game_steer(&g,r->route);
                else if(g.target!=r->route) game_press(&g,r->route>g.target?KEY_DOWN:KEY_UP);
                int kind=r->kind[r->route+1];
                if ((kind==LOW || kind==HIGH) && r->z<g.speed/2 && !g.jump_ms && !g.slide_ms)
                    game_press(&g,!g.motion?KEY_OK:kind==LOW?KEY_UP:KEY_DOWN);
            } else {
                for(int k=0;k<3;++k) if(r->kind[k]==COLUMN) {
                    if(g.motion) game_steer(&g,k-1);
                    else if(k-1!=g.target) game_press(&g,k-1>g.target?KEY_DOWN:KEY_UP);
                }
            }
        } else if(g.phase==PAUSED && g.phase_ms>660) game_press(&g,KEY_OK);
        counts[g.phase]++;
        scene_t *s=&scene[n&1];
        scene_prepare(s,&g,((n/83)*21)%103-2);
        if (s->count>max_commands) max_commands=s->count;
        assert(s->count<DRAW_LIMIT);
        scene_draw(s,reference,0,320);
        for(int y=0;y<320;y+=16) {
            region_t r;
            if(!scene_update(prev,s,strip,y,16,&r)) continue;
            assert(r.x0==0 && r.x1==240 && r.y0==y && r.y1==y+16);
            memcpy(lcd+y*240,strip,sizeof(strip));
        }
        if(memcmp(lcd,reference,sizeof(lcd))) {
            for(int k=0;k<320*240;++k) if(lcd[k]!=reference[k]) {
                fprintf(stderr,"frame %d at %d,%d: %04x != %04x\n",n,k%240,k/240,lcd[k],reference[k]);
                return 1;
            }
        }
        assert(lcd[0]==0 && lcd[319*240+239]==0);
        prev=s;
        if(g.phase==READY && g.motion && !g.calibrated && g.waiting_ms>=230)
            game_calibrated(&g);
        game_advance(&g,n%37==0 ? 149 : 25);
    }
    for(int i=0;i<6;i++) assert(counts[i]>0);
    printf("Skyrail: %d frames, all phases match, draw list peak %d/%d\n",frames,max_commands,DRAW_LIMIT);
}
