#include "paint.h"
#include "bsp_display_rounding.h"
#include <stdlib.h>
#include <string.h>
#include "sky_art.inc"

#ifndef SKYRAIL_EN
#define SKYRAIL_EN 0
#endif

// Reference one language at compile time. Unreferenced bitmaps are discarded,
// while scenery, actors, symbols and floor textures stay shared.
#if SKYRAIL_EN
#include "sky_labels_en.inc"
#define TEXT(id) (&a_en_##id)
#else
#define TEXT(id) (&a_##id)
#endif

#define LCD(rgb) (uint16_t)((((rgb)>>16)&0xf8) | (((rgb)>>13)&7) | (((rgb)<<3)&0xe000) | (((rgb)<<5)&0x1f00))
#define INK LCD(0x16213a)
#define BRASS LCD(0xffbc38)
#define WHITE LCD(0xfff6d2)
#define MINT LCD(0x6bffdc)
#define CORAL LCD(0xff6747)
#define PANEL LCD(0x213751)

static int maxi(int a,int b) { return a>b?a:b; }
static int mini(int a,int b) { return a<b?a:b; }
static int curve(unsigned a) { return wave[a&255]; }
static const image_t *const coin[] = {&a_coin0,&a_coin1,&a_coin2,&a_coin3,&a_coin4,&a_coin5};
static const image_t *const run[] = {&a_run0,&a_run1,&a_run2,&a_run3,&a_run4,&a_run5,&a_run6,&a_run7};
static const image_t *const obstacle[] = {NULL,&a_block,&a_hurdle,&a_gate};

typedef struct {
    uint16_t *dst;
    int first,end;
} band_t;

static void box(band_t p,int x,int y,int w,int h,uint16_t c) {
    int x0=maxi(0,x),x1=mini(SCENE_W,x+w);
    if (x0>=x1 || y>=p.end || y+h<=p.first) return;
    for (int row=maxi(p.first,y);row<mini(p.end,y+h);++row) {
        uint16_t *d=p.dst+(row-p.first)*SCENE_W;
        for (int i=x0;i<x1;++i) d[i]=c;
    }
}

static void pill(band_t p,int x,int y,int w,int h,uint16_t c) {
    if (y>=p.end || y+h<=p.first) return;
    box(p,x+3,y,w-6,h,c);
    box(p,x+1,y+1,w-2,h-2,c);
    box(p,x,y+3,w,h-6,c);
}

// Perspective at the courier is 1:1. All objects and paving use the
// same pinhole projection; its inverse is precomputed for floor scanlines.
static int project(int z) { return 72+1316000/(7000+z); }
static int center(const scene_t *s,int y) {
    int d=260-y;
    return 120+(s->twist*d*d)/32768;
}
static int lane_x(const scene_t *s,int lane,int y) {
    return center(s,y)+lane*66*(y-72)/188;
}

static void road(const scene_t *s, band_t p) {
    for (int y=p.first;y<p.end;++y) {
        uint16_t *row=p.dst+(y-p.first)*SCENE_W;
        int offset=20+s->pan;
        memcpy(row,data_sky+y*280+offset,SCENE_W*2);
        if (y<98) continue;
        int mid=center(s,y), radius=((y-72)*108+94)/188;
        int x0=maxi(mid-radius,0),x1=mini(mid+radius,SCENE_W);
        int tex_y=((s->travel+25088u+depth[y-98])/49u)&127;
        const uint16_t *tile=data_road+216*tex_y;
        int step=(216<<14)/(2*radius), u=step*(x0-mid+radius)+step/2;
        for (int x=x0;x<x1;++x,u+=step) row[x]=tile[u>>14];
    }
}

static void add(scene_t *s,const image_t *a,int cx,int top,int w,int h) {
    if (w<=0 || h<=0 || cx+w/2<=0 || cx-w/2>=SCENE_W || top>=SCENE_H || top+h<=0) return;
    if (s->count<DRAW_LIMIT) s->sprites[s->count++]=(sprite_t){a,cx-w/2,top,w,h};
}

static void stamp(scene_t *s,const image_t *a,int x,int y) {
    add(s,a,x,y,a->w,a->h);
}

static void ground(scene_t *s,const image_t *a,int x,int y,int lift) {
    int q=y-72;
    int w=maxi(2,(a->w*q+94)/188),h=maxi(2,(a->h*q+94)/188);
    add(s,NULL,x,y-1,w,maxi(2,w/7));
    add(s,a,x,y-h-lift*q/188,w,h);
}

static void scenery(scene_t *s) {
    int start=(int)(s->travel%5500u);
    for (int z=8*5500-start;z>=-2000;z-=5500) {
        if (z>FAR_MM) continue;
        int y=project(z);
        for (int side=-1;side<=1;side+=2)
            ground(s,&a_beacon,center(s,y)+side*116*(y-72)/188,y,0);
    }
    for (int i=0;i<8;++i) {
        int pos=(int)(s->t/14+i*19)%128;
        int x=i%2?224-pos/5:17+pos/5;
        x+=curve(s->t/7+i*33)/40;
        int y=74+pos;
        if (abs(x-center(s,y))>(y-72)*110/188+3) {
            add(s,&a_spark0,x,y,3+i%4,3+i%4);
        }
    }
}

static void course(scene_t *s) {
    if (s->g.phase==PAUSED || s->g.phase==RESULTS) return;
    if (s->g.phase==TITLE) {
        ground(s,&a_block,lane_x(s,-1,156),156,0);
        ground(s,&a_gate,lane_x(s,1,135),135,0);
        ground(s,&a_hurdle,lane_x(s,0,121),121,0);
        for (int j=0;j<6;j++) {
            int y=134+j*12;
            int x=lane_x(s,j>=3?1:0,y);
            ground(s,coin[(s->t/100+j)%6],x,y,15);
        }
        return;
    }
    for (int i=TRACK_ROWS-1;i>=0;--i) {
        const row_t *r=&s->g.track[i];
        if (r->z>FAR_MM+8000 || r->z < -1750) continue;
        if (r->z<=FAR_MM && !(r->passed && (s->g.phase==IMPACT || s->g.phase==RESULTS || s->g.flash_ms))) {
            int y=project(r->z);
            for (int j=-1;j<=1;++j) {
                const image_t *a=obstacle[r->kind[j+1]];
                if (a && !(r->passed && a==&a_gate))
                    ground(s,a,lane_x(s,j,y),y,0);
            }
        }
        for (int j=0;j<4;++j) {
            int z=r->z-(j+1)*COIN_SPACING;
            if (z>FAR_MM || z< -1300 || (r->taken&(1<<j))) continue;
            int y=project(z),x=lane_x(s,r->route,y);
            ground(s,coin[(s->t/92+j/2)%6],x,y,16+curve(s->t/5+j*18)/70);
        }
    }
}

static void runner(scene_t *s) {
    const game_t *g=&s->g;
    int x=120+g->lane*66/1024, y=g->phase==TITLE?224:260;
    int height=game_height(g);
    if (g->phase==RESULTS || g->phase==PAUSED) { x=120; y=228; height=0; }
    const image_t *pose=&a_idle;
    if (g->phase==PAUSED) {
        pose=&a_idle;
    } else if (g->phase==IMPACT || g->phase==RESULTS) {
        pose=&a_crash;
        int t=g->phase==IMPACT ? mini(g->phase_ms,460):460;
        height=(t*(460-t))/1340;
        x+=g->fall_side*15*t/460;
        for (int i=0;i<3;++i) {
            int k=i*85+s->t/3;
            stamp(s,&a_spark0,x+curve(k)/12,y-54-height+curve(k+64)/40);
        }
    } else if (g->jump_ms) {
        pose=g->jump_ms>630 ? &a_jump0:g->jump_ms<220 ? &a_jump2:&a_jump1;
    } else if (g->slide_ms) {
        pose=&a_slide;
    } else if (g->phase==RACING) {
        pose=run[(s->travel/465u)&7u];
    } else {
        height=curve(s->t/4)/190;
    }
    add(s,NULL,x,y-4,42-height/4,9);
    if (g->phase==RACING && !g->jump_ms) {
        for (int j=0;j<5;++j) {
            int off=(s->t/9+j*7)%32;
            int lane=j%2 ? -1:1;
            int size=3+(off/9);
            add(s,&a_spark0,x+lane*(5+off/2),y+off/2-6,size,size);
        }
    }
    if (g->phase!=PAUSED && (g->shield || g->flash_ms)) {
        for (int j=0;j<12;++j) {
            int k=s->t/6+j*256/12;
            int a=g->shield?34:34+(620-g->flash_ms)/11;
            int size=g->shield?4+j%4:g->flash_ms/63;
            add(s,&a_spark1,x+curve(k)*a/256,y-34-height+curve(k+64)*a/256,size,size);
        }
    }
    stamp(s,pose,x,y-62-height);
    if (g->sparkle_ms && g->phase==RACING) {
        for (int j=0;j<3;++j) {
            int k=230-j*51, reach=(240-g->sparkle_ms)/8;
            add(s,&a_spark0,x+curve(k)*(22+reach)/256,y-height-32+curve(k+64)*(24+reach)/256,
                g->sparkle_ms/27+2,g->sparkle_ms/27+2);
        }
    }
}

void scene_prepare(scene_t *s,const game_t *g,int battery) {
    s->g=*g;
    s->count=0;
    s->battery=battery;
    s->t=g->phase==TITLE || g->phase==READY ? g->phase_ms:g->elapsed;
    if (g->phase==IMPACT) s->t+=g->phase_ms;
    s->travel=(g->meters%862400u)*1000+g->mm;
    s->twist=(curve(s->travel/355u)*42+curve(s->travel/1040u)*18)/256;
    s->pan=-s->twist/4;
    scenery(s);
    course(s);
    runner(s);
    if (g->phase==RACING && g->track[0].passed && !g->flash_ms && g->track[0].z>=-1700) {
        const row_t *r=&g->track[0];
        int y=project(r->z);
        for (int j=-1;j<=1;++j) if (r->kind[j+1]==HIGH)
            ground(s,&a_gate,lane_x(s,j,y),y,0);
    }
}

// Clipped nearest-neighbor runs in Q14. Never write outside the current DMA strip.
static void blit(band_t p, const sprite_t *a) {
    int x0=maxi(0,a->x), x1=mini(SCENE_W,a->x+a->w);
    int y0=maxi(p.first,a->y), y1=mini(p.end,a->y+a->h);
    if (y0>=y1 || x0>=x1) return;
    if (!a->art) {
        for (int y=y0;y<y1;++y) {
            int d=2*(y-a->y)+1-a->h;
            int cut=d*d*a->w/(3*a->h*a->h);
            uint16_t *line=p.dst+(y-p.first)*SCENE_W;
            for (int x=maxi(x0,a->x+cut);x<mini(x1,a->x+a->w-cut);++x) {
                uint16_t c=__builtin_bswap16(line[x]);
                line[x]=__builtin_bswap16(((c>>1)&0x7bef)+((c>>3)&0x18e3));
            }
        }
        return;
    }
    const image_t *im=a->art;
    int du=(im->w<<14)/a->w, dv=(im->h<<14)/a->h;
    int v=dv*(y0-a->y)+dv/2;
    for (int y=y0;y<y1;++y,v+=dv) {
        const uint16_t *src=im->pixels+(v>>14)*im->w;
        uint16_t *d=p.dst+(y-p.first)*SCENE_W;
        int u=du*(x0-a->x)+du/2;
        for (int x=x0;x<x1;++x,u+=du) {
            uint16_t c=src[u>>14];
            if (c) d[x]=c;
        }
    }
}

static void label(band_t p,const image_t *im,int x,int y) {
    if (y>=p.end || y+im->h<=p.first) return;
    sprite_t a={im,x-im->w/2,y,im->w,im->h};
    blit(p,&a);
}

static const uint8_t digits[][7]={
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,2,12}
};

static void number(band_t p,unsigned n,int x,int y,int z,uint16_t c) {
    if (y>=p.end || y+7*z<=p.first) return;
    uint8_t s[6];
    int size=0;
    do {s[size++]=n%10;n/=10;} while (n && size<6);
    x-=(size*6-1)*z/2;
    for (int i=size-1;i>=0;--i,x+=6*z) {
        for (int v=0;v<7;++v) for (int u=0;u<5;++u)
            if (digits[s[i]][v]&(16>>u)) box(p,x+u*z,y+v*z,z,z,c);
    }
}

static void battery_icon(band_t p, int b) {
    if (b<0 || p.first>22) return;
    box(p,202,11,19,10,INK);
    box(p,221,14,2,4,INK);
    box(p,203,12,17,8,WHITE);
    box(p,204,13,15,6,INK);
    box(p,204,13,mini(100,b)*15/100,6,b<15?CORAL:MINT);
}

static void sound_hint(band_t p,bool muted) {
    if (p.first>=26 || p.end<=10) return;
    pill(p,9,10,52,16,INK);
#if SKYRAIL_EN
    label(p,TEXT(hold),24,11);
#else
    // Reuse the first two glyphs of “长按确定暂停” at native resolution.
    for (int y=maxi(p.first,11);y<mini(p.end,25);++y) {
        uint16_t *dst=p.dst+(y-p.first)*SCENE_W+12;
        const uint16_t *src=a_pausekey.pixels+(y-11)*a_pausekey.w;
        for (int x=0;x<24;++x) if (src[x]) dst[x]=src[x];
    }
#endif
    // Up key, speaker cone, then either two sound waves or a red cross.
    for (int i=0;i<4;++i) box(p,40-i,13+i,1+2*i,1,BRASS);
    box(p,39,17,3,5,BRASS);
    uint16_t color=muted?CORAL:WHITE;
    box(p,46,16,3,4,color);
    for (int i=0;i<3;++i) box(p,49+i,15-i,1,6+i*2,color);
    if (muted) {
        for (int i=0;i<5;++i) {
            box(p,53+i,15+i,1,2,CORAL);
            box(p,57-i,15+i,1,2,CORAL);
        }
    } else {
        for (int i=0;i<4;++i) {
            box(p,57-i/2,17-i,1,1,MINT);
            box(p,57-i/2,18+i,1,1,MINT);
        }
        box(p,54,17,1,2,MINT);
        box(p,53,16,1,1,MINT);
        box(p,53,19,1,1,MINT);
    }
}

static void menu(band_t p,const scene_t *s) {
    const game_t *g=&s->g;
    sound_hint(p,g->muted);
    if (g->phase==TITLE) {
        pill(p,64,10,112,16,INK);
        label(p,TEXT(tag),120,14);
        label(p,TEXT(logo),120,27);
        label(p,&a_spark0,23,39);
        label(p,&a_spark0,216,57);
        if (g->best>0) {
            pill(p,62,86,116,23,INK);
            label(p,TEXT(best),85,90);
            number(p,g->best,133,90,g->best>=10000?1:2,WHITE);
            label(p,TEXT(meter),166,90);
        }
    } else {
        pill(p,26,38,188,132,INK);
        pill(p,28,40,184,128,BRASS);
        pill(p,29,41,182,126,PANEL);
        bool pause=g->phase==PAUSED;
        label(p,pause?TEXT(paused):g->personal_best?TEXT(record):TEXT(end),120,50);
        number(p,g->meters,91,82,g->meters>=10000?2:3,WHITE);
        label(p,TEXT(meter),138,88);
        sprite_t money={&a_coin0,150,84,16,16};
        blit(p,&money);
        number(p,g->coins,183,88,1,BRASS);
        box(p,53,111,134,1,LCD(0x436079));
        label(p,TEXT(best),84,119);
        number(p,g->best,132,120,g->best>=100000?1:2,BRASS);
        label(p,TEXT(meter),174,120);
        const image_t *why=g->impact_kind==COLUMN ? TEXT(needlane):
                           g->impact_kind==HIGH ? TEXT(needslide):TEXT(needjump);
#if SKYRAIL_EN
        if (pause) why=g->motion ? TEXT(steertilt) : g->motion_lost ? TEXT(lost) : TEXT(steerkey);
#else
        if (pause) why=g->motion ? TEXT(pausetilt) : g->motion_lost ? TEXT(lost) : TEXT(pausekey);
#endif
        label(p,why,120,143);
    }
    if (p.end<=231) return;
    pill(p,18,233,204,78,INK);
    pill(p,20,235,200,74,LCD(0x416576));
    pill(p,21,236,198,72,PANEL);
    const image_t *mode=g->motion?TEXT(tilt):TEXT(key);
#if SKYRAIL_EN
    // Center the two labels as a group, leaving a fixed gap in both modes.
    int gap=12;
    int left=120-(mode->w+gap+TEXT(switch)->w)/2;
    label(p,mode,g->sensor?left+mode->w/2:120,241);
    if (g->sensor) label(p,TEXT(switch),left+mode->w+gap+TEXT(switch)->w/2,243);
#else
    label(p,mode,g->sensor?92:120,241);
    if (g->sensor) label(p,TEXT(switch),152,243);
#endif
    label(p,g->motion?TEXT(tilthelp):TEXT(keyhelp),120,260);
    int bounce=(g->phase_ms/500)%2;
    pill(p,59,280,122,24,INK);
    pill(p,60,279+bounce,120,23,LCD(0xe87a2b));
    pill(p,60,278+bounce,120,21,BRASS);
    box(p,64,278+bounce,112,2,WHITE);
    label(p,g->phase==TITLE?TEXT(go):g->phase==PAUSED?TEXT(resume):TEXT(retry),120,281+bounce);
    for (int i=-4;i<=4;++i) {
        int d=abs(i);
        box(p,75+d,289+i+bounce,5-d,1,INK);
        box(p,161,289+i+bounce,5-d,1,INK);
    }
}

static void hud(band_t p,const scene_t *s) {
    const game_t *g=&s->g;
    if (p.first>=90) return;
    pill(p,13,8,88,24,INK);
    number(p,g->meters,48,13,g->meters>99999?1:2,WHITE);
    label(p,TEXT(meter),88,13);
    pill(p,106,8,86,24,INK);
    sprite_t coin0={&a_coin0,111,11,17,17};
    blit(p,&coin0);
    number(p,g->coins,160,12,g->coins>9999?1:2,BRASS);
    box(p,112,28,72,2,LCD(0x394462));
    box(p,112,28,g->shield?72:g->charge*6,2,g->shield?MINT:BRASS);
    if (g->phase==READY) {
        if (g->motion) {
            pill(p,58,43,124,37,INK);
            label(p,g->calibrated?&a_checked:&a_level,75,55);
            label(p,g->calibrated?TEXT(centered):TEXT(neutral),115,54);
        } else {
            pill(p,66,43,108,37,INK);
            label(p,TEXT(ready),105,54);
        }
        number(p,3-g->phase_ms/500,g->motion?164:154,51,3,BRASS);
        return;
    }
    const image_t *tip=NULL;
    uint16_t tone=BRASS;
    switch (game_hint(g)) {
        case HINT_JUMP: tip=g->motion?TEXT(jump):TEXT(keyjump); tone=CORAL; break;
        case HINT_SLIDE: tip=g->motion?TEXT(duck):TEXT(keyduck); tone=MINT; break;
        case HINT_LEFT: tip=g->motion?TEXT(left):TEXT(keyleft); break;
        case HINT_RIGHT: tip=g->motion?TEXT(right):TEXT(keyright); break;
        default: break;
    }
    if (tip && g->phase==RACING) {
        pill(p,78,46,84,28,tone);
        pill(p,80,48,80,24,INK);
        label(p,tip,120,52);
    } else if (g->elapsed<1800 && g->phase==RACING) {
        const image_t *pause=g->motion?TEXT(pausetilt):TEXT(pausekey);
        int w=maxi(90,pause->w+14);
        pill(p,120-w/2,48,w,23,INK);
        label(p,pause,120,52);
    }
}

void scene_draw(const scene_t *s,uint16_t *out,int y,int rows) {
    band_t p={out,y,y+rows};
    road(s,p);
    for (int i=0;i<s->count;++i) blit(p,&s->sprites[i]);
    if (s->g.phase==TITLE || s->g.phase==RESULTS || s->g.phase==PAUSED) menu(p,s);
    else hud(p,s);
    battery_icon(p,s->battery);
    if (y>=30 && y+rows<=290) return;
    for (int j=y;j<y+rows;++j) {
        if (j>=30 && j<290) continue;
        int32_t left,right;
        if (bsp_display_rounded_row_span(j,SCENE_W,SCENE_H,30,&left,&right)) {
            uint16_t *d=out+(j-y)*SCENE_W;
            memset(d,0,2*left);
            memset(d+right+1,0,2*(SCENE_W-right-1));
        }
    }
}

bool scene_update(const scene_t *old,const scene_t *s,uint16_t *out,
                  int y,int rows,region_t *r) {
    // Scrolling pavement changes every row, sky only with parallax or HUD.
    if (old && s->g.phase==old->g.phase && old->battery==s->battery &&
        old->g.motion==s->g.motion && old->g.sensor==s->g.sensor &&
        old->g.motion_lost==s->g.motion_lost &&
        (old->g.muted==s->g.muted || y>=26 || y+rows<=10)) {
        if (s->g.phase==RESULTS || s->g.phase==PAUSED) {
            if (y+rows<=278 || (s->g.phase_ms/500)%2==(old->g.phase_ms/500)%2) return false;
        }
        if (s->g.phase==TITLE && y+rows<=74) return false;
        if (s->g.phase==RACING && old->pan==s->pan && y+rows<=32 &&
            old->g.meters==s->g.meters && old->g.coins==s->g.coins &&
            old->g.shield==s->g.shield) return false;
    }
    *r=(region_t){0,y,SCENE_W,y+rows};
    scene_draw(s,out,y,rows);
    return true;
}
