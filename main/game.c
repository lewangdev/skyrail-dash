#include "game.h"
#include <stdlib.h>
#include <string.h>

static int min_i(int x,int y) { return x < y ? x : y; }
static int max_i(int x,int y) { return x > y ? x : y; }
static void enter(game_t *g, phase_t phase) {
    g->phase = phase;
    g->up_pending=false;
    g->phase_ms = 0;
    if (phase==READY) {
        g->calibrated=false;
        g->waiting_ms=0;
        g->motion_lost=false;
    }
}

static uint32_t random_word(game_t *g) {
    uint32_t x=g->seed;
    x ^= x<<13;
    x ^= x>>17;
    x ^= x<<5;
    return g->seed=x;
}

static void make_row(game_t *g, row_t *r, int distance, int last_lane) {
    uint32_t n=g->serial++;
    uint32_t rnd=random_word(g);
    int lane = last_lane;
    *r = (row_t){.z=distance};
    if (n==0) {
        // First coin chain leads to a low barrier. Both side lanes are safe.
        r->kind[1]=LOW;
    } else if (n==1) {
        r->kind[0]=r->kind[1]=COLUMN;
        lane=1;
    } else if (n==2) {
        for (int i=0;i<3;++i) r->kind[i]=HIGH;
    } else {
        // Consecutive suggested routes never require a two-lane cut.
        if (last_lane==0) lane=(rnd&1)?1:-1;
        else lane=0;
        int pattern=(rnd>>2)%8;
        if (pattern<3) {
            for (int i=0;i<3;++i) if (i!=lane+1) r->kind[i]=COLUMN;
        } else if (pattern<5) {
            lane=last_lane;
            for (int i=0;i<3;++i) r->kind[i]=pattern==3 ? LOW : HIGH;
        } else if (pattern<7) {
            r->kind[last_lane+1]=(rnd&32)?LOW:HIGH;
            r->kind[1-lane-last_lane]=COLUMN;
            r->kind[lane+1]=CLEAR;
        } else {
            r->kind[last_lane+1]=COLUMN;
        }
    }
    r->route=(int8_t)lane;
}

static void new_track(game_t *g) {
    int z=22500;
    for (int i=0;i<TRACK_ROWS;++i) {
        make_row(g,&g->track[i],z,i ? g->track[i-1].route : 0);
        z+=17000;
    }
}

void game_init(game_t *g, uint32_t seed, uint32_t best) {
    *g=(game_t){.seed=seed?seed:1234567u,.best=best,.speed=8000};
    new_track(g);
}

void game_sensor(game_t *g, bool available) {
    g->sensor=available;
    if (!available && g->motion) {
        g->motion=false;
        // Never leave the player racing without a way to steer.
        if (g->phase==READY || g->phase==RACING) {
            g->motion_lost=true;
            enter(g,PAUSED);
        }
    }
    // Do not switch back during an active countdown or after an interruption.
    if (!g->chosen && g->phase==TITLE) g->motion=available;
}

void game_calibrated(game_t *g) {
    if (g->motion && g->phase==READY && !g->calibrated) {
        g->calibrated=true;
        g->target=0;
    }
}

void game_steer(game_t *g, int lane) {
    if (g->motion && g->calibrated && (g->phase==RACING || g->phase==READY))
        g->target=max_i(-1,min_i(1,lane));
}

static const row_t *upcoming(const game_t *g) {
    for (int i=0;i<TRACK_ROWS;++i) if (!g->track[i].passed) return &g->track[i];
    return NULL;
}

hint_t game_hint(const game_t *g) {
    const row_t *r=upcoming(g);
    if (!r || r->z > g->speed*14/10) return HINT_NONE;
    int lane=g->target;
    if (r->kind[lane+1]!=COLUMN && r->z>g->speed*77/100) return HINT_NONE;
    switch (r->kind[lane+1]) {
        case COLUMN: return r->route<lane ? HINT_LEFT : HINT_RIGHT;
        case LOW: return g->jump_ms ? HINT_NONE : HINT_JUMP;
        case HIGH: return g->slide_ms ? HINT_NONE : HINT_SLIDE;
        default: return HINT_NONE;
    }
}

static void start(game_t *g) {
    bool has=g->sensor, motion=g->motion, chosen=g->chosen, muted=g->muted;
    game_init(g,g->seed,g->best);
    g->sensor=has; g->motion=motion; g->chosen=chosen; g->muted=muted;
    enter(g,READY);
}

void game_press(game_t *g,control_t key) {
    // In menus distinguish a tap from a hold. During a run the first
    // press acts immediately and holding the button never changes volume.
    if (key==UP_PRESSED) {
        if (g->phase==TITLE || g->phase==PAUSED || g->phase==RESULTS) {
            g->up_pending=true;
            return;
        }
        key=KEY_UP;
    } else if (key==UP_HELD || key==UP_RELEASED) {
        if (!g->up_pending) return;
        g->up_pending=false;
        if (key==UP_HELD) {
            g->muted=!g->muted;
            return;
        }
        key=KEY_UP;
    }
    if (g->phase==IMPACT || g->phase==READY) return;
    if (g->phase!=RACING) {
        if (key==KEY_UP || key==KEY_DOWN) {
            if (g->sensor) {
                g->motion=!g->motion;
                g->chosen=true;
                g->motion_lost=false;
            }
        } else if (key==KEY_OK) {
            if (g->phase==PAUSED) enter(g,READY);
            else start(g);
        }
        return;
    }
    if ((g->motion && key==KEY_OK) || key==HOLD_OK) {
        enter(g,PAUSED);
        return;
    }
    if (!g->motion && key!=KEY_OK) {
        g->target=max_i(-1,min_i(g->target+(key==KEY_UP?-1:1),1));
        return;
    }
    if (g->jump_ms || g->slide_ms) return;
    const row_t *r=upcoming(g);
    if (g->motion ? key==KEY_DOWN : (r && r->kind[g->target+1]==HIGH)) {
        g->slide_ms=SLIDE_MS;
    } else {
        g->jump_ms=JUMP_MS;
    }
}

int game_height(const game_t *g) {
    // Ballistic trajectory. A little grace at either end of the takeoff.
    int t=g->jump_ms;
    return (4*66*t*(JUMP_MS-t))/(JUMP_MS*JUMP_MS);
}

static void hit(game_t *g, int kind) {
    if (g->shield) {
        g->shield=false;
        g->flash_ms=620;
        return;
    }
    g->impact_kind=kind;
    g->fall_side=g->lane>0 ? -1 : 1;
    g->personal_best=g->meters>g->best;
    if (g->personal_best) g->best=g->meters;
    enter(g,IMPACT);
}

static void track_step(game_t *g,int ms) {
    // Integrate bounded fixed steps. Both money and collision checks use
    // crossings of z=0, so skipped LCD frames cannot skip a barrier.
    g->speed=8000+(int)(g->meters<600 ? g->meters : 600)*12;
    g->sub_mm+=g->speed*ms;
    int shift=g->sub_mm/1000;
    g->sub_mm%=1000;
    g->mm+=shift;
    if (g->mm>=1000) {g->mm-=1000; ++g->meters;}
    int dx=g->target*LANE_STEP-g->lane;
    g->lane+=max_i(-7*ms,min_i(7*ms,dx));
    g->jump_ms=max_i(g->jump_ms-ms,0);
    g->slide_ms=max_i(g->slide_ms-ms,0);
    g->flash_ms=max_i(g->flash_ms-ms,0);
    g->sparkle_ms=max_i(g->sparkle_ms-ms,0);
    for (int i=0;i<TRACK_ROWS;++i) {
        row_t *r=&g->track[i];
        r->z-=shift;
        if (r->passed) continue;
        for (int j=0;j<4;++j) {
            int z=r->z-(j+1)*COIN_SPACING;
            if (z>0 || z+shift<=0 || (r->taken&(1<<j))) continue;
            if (abs(g->lane-r->route*LANE_STEP)<540) {
                r->taken|=(1<<j);
                ++g->coins;
                g->sparkle_ms=240;
                if (!g->shield && ++g->charge==SHIELD_COINS) {
                    g->shield=true;
                    g->charge=0;
                }
            }
        }
        if (r->z<=0) {
            r->passed=true;
            int lane=(g->lane+1536)/1024;
            int kind=r->kind[lane];
            bool low=kind==LOW && (g->jump_ms<40 || g->jump_ms>JUMP_MS-26);
            bool high=kind==HIGH && !g->slide_ms;
            if (kind==COLUMN || low || high) hit(g,kind);
        }
    }
    if (g->track[0].z < -3000) {
        memmove(g->track,g->track+1,(TRACK_ROWS-1)*sizeof(row_t));
        const row_t *prev=&g->track[TRACK_ROWS-2];
        int gap=16000+(int)(random_word(g)%3600);
        make_row(g,&g->track[TRACK_ROWS-1],prev->z+gap,prev->route);
    }
}

void game_advance(game_t *g, unsigned ms) {
    if (ms>250) ms=250;
    while (ms) {
        int dt=(int)(ms>10?10:ms);
        ms-=dt;
        // Motion input must belong to this countdown. No distance or countdown
        // elapses while the player finds a neutral grip.
        if (g->phase==READY && g->motion && !g->calibrated) {
            g->waiting_ms+=(unsigned)dt;
            if (g->waiting_ms>=4000) {
                g->motion=false;
                g->motion_lost=true;
                enter(g,PAUSED);
            }
            continue;
        }
        g->phase_ms+=dt;
        if (g->phase==READY && g->phase_ms>=1500) enter(g,RACING);
        else if (g->phase==RACING) {
            g->elapsed+=dt;
            track_step(g,dt);
        } else if (g->phase==IMPACT && g->phase_ms>=880) {
            enter(g,RESULTS);
        }
    }
}
