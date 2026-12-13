#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { TRACK_ROWS = 6, LANE_STEP = 1024, JUMP_MS = 860, SLIDE_MS = 850,
       SHIELD_COINS = 12, COIN_SPACING = 2000, FAR_MM = 43500 };
typedef enum { TITLE, READY, RACING, PAUSED, IMPACT, RESULTS } phase_t;
typedef enum { CLEAR, COLUMN, LOW, HIGH } obstacle_t;
typedef enum { KEY_UP, KEY_DOWN, KEY_OK, HOLD_OK, UP_PRESSED, UP_HELD, UP_RELEASED } control_t;
typedef enum { HINT_NONE, HINT_LEFT, HINT_RIGHT, HINT_JUMP, HINT_SLIDE } hint_t;

typedef struct {
    int32_t z;                 // Distance in mm. Positive is ahead.
    uint8_t kind[3];           // Left, center, right.
    int8_t route;              // Signed lane holding the coin chain.
    uint8_t taken;
    bool passed;
} row_t;

typedef struct {
    phase_t phase;
    bool sensor, motion, chosen, shield, personal_best;
    bool calibrated, motion_lost, muted, up_pending;
    unsigned waiting_ms;
    uint32_t seed, elapsed, phase_ms, meters, best, coins, serial;
    int speed, sub_mm, mm, lane, target;
    int jump_ms, slide_ms, flash_ms, sparkle_ms, charge;
    int fall_side, impact_kind;
    row_t track[TRACK_ROWS];
} game_t;

void game_init(game_t *g, uint32_t seed, uint32_t best);
void game_sensor(game_t *g, bool available);
void game_calibrated(game_t *g);
void game_steer(game_t *g, int lane);
void game_press(game_t *g, control_t button);
void game_advance(game_t *g, unsigned ms);
int game_height(const game_t *g);
hint_t game_hint(const game_t *g);
