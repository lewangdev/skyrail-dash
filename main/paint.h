#pragma once
#include "game.h"

enum { SCENE_W=240, SCENE_H=320, DRAW_LIMIT=136 };
typedef struct { int w,h; const uint16_t *pixels; } image_t;
typedef struct { const image_t *art; int16_t x,y,w,h; } sprite_t;
typedef struct {
    game_t g;
    int battery,twist,pan,count;
    unsigned travel,t;
    sprite_t sprites[DRAW_LIMIT];
} scene_t;
typedef struct { int x0,y0,x1,y1; } region_t;

void scene_prepare(scene_t *scene, const game_t *g, int battery_percent);
void scene_draw(const scene_t *scene, uint16_t *out, int y, int rows);
bool scene_update(const scene_t *old, const scene_t *scene, uint16_t *out,
                  int y, int rows, region_t *r);
