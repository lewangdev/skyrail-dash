#include "paint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t lcd[SCENE_W*SCENE_H], reference[SCENE_W*SCENE_H], strip[SCENE_W*16];
static scene_t scene[2];

#if defined(SKYRAIL_EN) && SKYRAIL_EN
#include "sky_labels_en.inc"

// Verify ink pixel by pixel against the finished frame, including the LCD
// round mask. A clipped glyph or later sprite covering it must fail the test.
static void render_page(const game_t *g) {
    scene_prepare(&scene[0],g,100);
    scene_draw(&scene[0],reference,0,SCENE_H);
}
static void check_label(const image_t *im,int cx,int top,int left,int right,int bottom) {
    int x0=cx-im->w/2;
    assert(x0>=left && x0+im->w<=right && top+im->h<=bottom);
    for (int y=0;y<im->h;++y) for (int x=0;x<im->w;++x) {
        uint16_t c=im->pixels[y*im->w+x];
        if (c) assert(reference[(top+y)*SCENE_W+x0+x]==c);
    }
}

static void test_english_layout(void) {
    game_t g;
    game_init(&g,11,9999);
    g.meters=g.coins=9999;
    g.sensor=true;
    for (int motion=0;motion<=1;++motion) {
        g.motion=motion;
        g.phase=TITLE;
        render_page(&g);
        check_label(&a_en_hold,24,11,11,37,25);
        check_label(&a_en_tag,120,14,65,175,25);
        check_label(&a_en_logo,120,27,29,210,85);
        check_label(&a_en_best,85,90,64,108,106);
        check_label(&a_en_meter,166,90,157,176,106);
        const image_t *mode=motion?&a_en_tilt:&a_en_key;
        int start=120-(mode->w+12+a_en_switch.w)/2;
        check_label(mode,start+mode->w/2,241,25,start+mode->w,257);
        check_label(&a_en_switch,start+mode->w+12+a_en_switch.w/2,243,start+mode->w+8,215,257);
        check_label(motion?&a_en_tilthelp:&a_en_keyhelp,120,260,25,215,277);
        check_label(&a_en_go,120,281,81,159,298);

        g.phase=READY;
        g.calibrated=false;
        render_page(&g);
        check_label(&a_en_meter,88,13,79,98,30);
        if (motion) {
            check_label(&a_en_neutral,115,54,85,154,71);
            g.calibrated=true;
            render_page(&g);
            check_label(&a_en_centered,115,54,85,154,71);
        } else check_label(&a_en_ready,105,54,69,145,71);

        g.phase=RACING;
        g.elapsed=0;
        g.track[0].z=22500;
        render_page(&g);
        check_label(motion?&a_en_pausetilt:&a_en_pausekey,120,52,65,175,70);
        const image_t *tips[]={motion?&a_en_jump:&a_en_keyjump,motion?&a_en_duck:&a_en_keyduck,
                               motion?&a_en_left:&a_en_keyleft,motion?&a_en_right:&a_en_keyright};
        g.track[0].z=4000;
        for (int i=0;i<4;++i) {
            g.track[0].kind[1]=i==0?LOW:i==1?HIGH:COLUMN;
            g.track[0].route=i==2?-1:1;
            render_page(&g);
            check_label(tips[i],120,52,83,157,71);
        }
        g.phase=PAUSED;
        g.motion_lost=false;
        render_page(&g);
        check_label(&a_en_paused,120,50,35,205,79);
        check_label(&a_en_resume,120,281,81,159,298);
        check_label(motion?&a_en_steertilt:&a_en_steerkey,120,143,35,205,164);
        if (!motion) {
            g.motion_lost=true;
            render_page(&g);
            check_label(&a_en_lost,120,143,35,205,164);
        }
    }
    g.phase=RESULTS;
    g.best=99999;
    const image_t *reasons[]={&a_en_needlane,&a_en_needjump,&a_en_needslide};
    for (int i=0;i<3;++i) {
        g.impact_kind=(int[]){COLUMN,LOW,HIGH}[i];
        g.personal_best=i==2;
        render_page(&g);
        check_label(g.personal_best?&a_en_record:&a_en_end,120,50,35,205,79);
        check_label(&a_en_meter,138,88,128,148,108);
        check_label(&a_en_best,84,119,34,102,138);
        check_label(&a_en_meter,174,120,164,205,138);
        check_label(reasons[i],120,143,35,205,164);
        check_label(&a_en_retry,120,281,81,159,298);
    }
    puts("English UI: all 35 labels fit, no clipped or obscured glyphs");
}
#endif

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
#if defined(SKYRAIL_EN) && SKYRAIL_EN
    test_english_layout();
#endif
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
