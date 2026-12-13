// Pure simulation checks. All synthetic input uses the same public calls as the device.
#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void advance(game_t *g, unsigned ms)
{
    while (ms > 100) {
        game_advance(g, 100);
        ms -= 100;
    }
    game_advance(g, ms);
}

static void ready(game_t *g)
{
    assert(g->phase == READY);
    uint32_t elapsed = g->elapsed;
    game_press(g, KEY_OK);
    if (g->motion) {
        assert(!g->calibrated);
        advance(g, 325);
        assert(g->phase == READY && g->phase_ms == 0 && g->elapsed == elapsed);
        game_calibrated(g);
        assert(g->calibrated);
    }
    advance(g, 1499);
    assert(g->phase == READY && g->elapsed == elapsed);
    game_advance(g, 1);
    assert(g->phase == RACING && g->elapsed == elapsed);
}

static game_t race(uint32_t seed, bool motion, uint32_t best)
{
    game_t g;
    game_init(&g, seed, best);
    assert(g.phase == TITLE && g.best == best);
    game_sensor(&g, motion);
    assert(g.motion == motion);
    game_press(&g, KEY_OK);
    ready(&g);
    return g;
}

static void controls(void)
{
    game_t unstable;
    game_init(&unstable, 23, 0);
    game_sensor(&unstable, true);
    game_calibrated(&unstable); // A stale completion from the title is ignored.
    game_press(&unstable, KEY_OK);
    game_steer(&unstable, -1);
    advance(&unstable, 3999);
    assert(unstable.phase == READY && !unstable.calibrated && !unstable.target);
    advance(&unstable, 1);
    assert(unstable.phase == PAUSED && !unstable.motion && unstable.motion_lost);
    game_press(&unstable, KEY_UP);
    assert(unstable.motion && !unstable.motion_lost);
    game_press(&unstable, KEY_OK);
    ready(&unstable);
    game_sensor(&unstable, false);
    game_sensor(&unstable, true);
    assert(unstable.phase == PAUSED && !unstable.motion && unstable.motion_lost);
    game_press(&unstable, KEY_OK);
    game_calibrated(&unstable);
    assert(!unstable.calibrated);
    ready(&unstable);
    assert(!unstable.motion && !unstable.motion_lost);

    game_t g;
    game_init(&g, 0, 17);
    game_sensor(&g, true);
    assert(g.motion);
    game_press(&g, KEY_UP);
    assert(!g.motion);
    game_sensor(&g, true);
    assert(!g.motion); // Detection must not override a deliberate key-mode selection.
    game_press(&g, KEY_OK);
    ready(&g);
    game_press(&g, KEY_UP);
    game_press(&g, KEY_UP);
    game_steer(&g, 1);
    assert(g.target == -1);
    game_advance(&g, 60);
    assert(g.lane < 0 && g.lane > -LANE_STEP);
    game_advance(&g, 120);
    assert(g.lane == -LANE_STEP);
    game_press(&g, KEY_DOWN);
    game_press(&g, KEY_DOWN);
    game_press(&g, KEY_DOWN);
    game_advance(&g, 180);
    assert(g.target == 1 && g.lane > 0);
    game_press(&g, KEY_OK);
    assert(g.jump_ms && !g.slide_ms);
    game_press(&g, HOLD_OK);
    assert(g.phase == PAUSED);
    game_t frozen = g;
    advance(&g, 2400);
    assert(g.elapsed == frozen.elapsed && g.mm == frozen.mm && g.meters == frozen.meters);
    assert(g.lane == frozen.lane && g.jump_ms == frozen.jump_ms);
    assert(g.coins == frozen.coins && g.track[0].z == frozen.track[0].z);
    game_press(&g, KEY_DOWN);
    assert(g.motion);
    game_press(&g, KEY_OK);
    ready(&g);
    game_steer(&g, -7);
    assert(g.target == -1);
    game_steer(&g, 9);
    assert(g.target == 1);
    game_press(&g, KEY_OK);
    assert(g.phase == PAUSED);
    game_press(&g, KEY_OK);
    game_sensor(&g, false);
    assert(g.phase == PAUSED && !g.motion);
    game_press(&g, KEY_OK);
    ready(&g);
    game_press(&g, KEY_UP);
    assert(g.target == 0);
    game_advance(&g, 20);
    assert(g.elapsed == frozen.elapsed + 20);

    g = race(42, true, 0);
    game_sensor(&g, false);
    assert(g.phase == PAUSED && !g.motion && !g.sensor);
}

static void trajectory(void)
{
    game_t g = race(42, true, 0);
    assert(game_height(&g) == 0);
    game_press(&g, KEY_UP);
    game_press(&g, KEY_DOWN);
    assert(g.jump_ms == JUMP_MS && !g.slide_ms);
    advance(&g, JUMP_MS / 4);
    int height = game_height(&g);
    advance(&g, JUMP_MS / 4);
    assert(game_height(&g) > height && height > 0);
    assert(game_height(&g) > 26); // Above the low beam at the apex.
    advance(&g, JUMP_MS / 4);
    assert(game_height(&g) == height);
    advance(&g, JUMP_MS / 4);
    assert(game_height(&g) == 0 && !g.jump_ms);
    game_press(&g, KEY_DOWN);
    game_press(&g, KEY_UP);
    assert(g.slide_ms == SLIDE_MS && !g.jump_ms);
    advance(&g, SLIDE_MS);
    assert(!g.slide_ms && !g.jump_ms);
}

static void hazards(void)
{
    for (int kind = CLEAR; kind <= HIGH; ++kind) {
        for (int action = 0; action <= 2; ++action) {
            game_t g = race(2, true, 10);
            g.track[0].kind[1] = (uint8_t)kind;
            g.track[0].z = 1000;
            if (action == 1) game_press(&g, KEY_UP);
            if (action == 2) game_press(&g, KEY_DOWN);
            game_advance(&g, 250); // One late frame straddles the obstacle.
            bool safe = kind == CLEAR || (kind == LOW && action == 1)
                        || (kind == HIGH && action == 2);
            assert(g.track[0].passed);
            assert(g.phase == (safe ? RACING : IMPACT));
            if (!safe) assert(g.impact_kind == kind && !g.personal_best && g.best == 10);
        }
    }
    game_t g = race(2, false, 0);
    g.track[0].kind[1] = HIGH;
    g.track[0].z = 2300;
    assert(game_hint(&g) == HINT_SLIDE);
    game_press(&g, KEY_OK);
    assert(g.slide_ms && !g.jump_ms && game_hint(&g) == HINT_NONE);
    advance(&g, 400);
    assert(g.phase == RACING && g.track[0].passed);

    g = race(2, false, 0);
    g.track[0].z = 2300;
    assert(game_hint(&g) == HINT_JUMP);
    game_press(&g, KEY_OK);
    advance(&g, 400);
    assert(g.phase == RACING && g.track[0].passed);
    for (int lane = -1; lane <= 1; lane += 2) {
        g = race(2, false, 0);
        g.track[0].kind[1] = COLUMN;
        g.track[0].route = (int8_t)lane;
        g.track[0].z = 1200;
        assert(game_hint(&g) == (lane < 0 ? HINT_LEFT : HINT_RIGHT));
        game_press(&g, lane < 0 ? KEY_UP : KEY_DOWN);
        game_advance(&g, 240);
        assert(g.phase == RACING && g.track[0].passed);
    }
}

static void shield_and_retry(void)
{
    game_t g = race(101, true, 1);
    // One coin short. Enter a chain just before the first pickup.
    g.coins = g.charge = SHIELD_COINS - 1;
    g.track[0].z = 4 * COIN_SPACING + 80;
    g.track[0].kind[1] = COLUMN;
    game_advance(&g, 10); // Exact equality at the coin plane.
    assert(g.coins == SHIELD_COINS && g.shield && g.charge == 0);
    game_advance(&g, 10);
    assert(g.coins == SHIELD_COINS);
    advance(&g, 1100);
    assert(g.coins == SHIELD_COINS + 3 && g.track[0].taken == 15);
    assert(g.track[0].passed && g.phase == RACING && !g.shield && g.flash_ms > 0);
    advance(&g, 650);
    assert(!g.flash_ms);
    // No more protection: the second column ends the run.
    for (int i = 0; i < 200 && g.phase == RACING; ++i) game_advance(&g, 20);
    assert(g.phase == IMPACT && g.impact_kind == COLUMN && g.personal_best);
    assert(g.meters > 1 && g.best == g.meters);
    uint32_t best = g.best;
    game_press(&g, KEY_OK);
    assert(g.phase == IMPACT);
    advance(&g, 950);
    assert(g.phase == RESULTS && g.best == best && g.meters == best);
    game_press(&g, KEY_OK);
    ready(&g);
    assert(g.motion && g.best == best && !g.coins && !g.meters && !g.mm);
    assert(!g.charge && !g.shield && !g.jump_ms && !g.slide_ms && !g.personal_best);
}

static void check_row(const row_t *r, int previous)
{
    assert(r->route >= -1 && r->route <= 1);
    assert(abs(r->route - previous) <= 1);
    assert(r->kind[r->route + 1] != COLUMN);
    for (int i = 0; i < 3; ++i) assert(r->kind[i] <= HIGH);
}

// Follow each generated coin trail with legal input only. A shield could mask a
// bad row, so check that none breaks and that every individual pickup counts.
static void follow_route(uint32_t seed, bool motion)
{
    game_t g = race(seed, motion, 0);
    unsigned completed = 0;
    int last_speed = g.speed;
    unsigned kinds[4] = {0};
    for (int n = 0; n < 30000 && completed < 200; ++n) {
        int i = g.track[0].passed ? 1 : 0;
        row_t *r = &g.track[i];
        assert(!r->passed && r->z > 0);
        int kind = r->kind[r->route+1];
        if (motion) game_steer(&g, r->route);
        else if (g.target != r->route)
            game_press(&g, r->route < g.target ? KEY_UP : KEY_DOWN);
        assert(g.target == r->route);
        if (r->z <= g.speed / 2 && !g.jump_ms && !g.slide_ms &&
            (kind == LOW || kind == HIGH))
            game_press(&g, !motion ? KEY_OK : kind == HIGH ? KEY_DOWN : KEY_UP);
        game_advance(&g, n % 41 == 0 ? 230 : 16 + n % 13);
        assert(g.phase == RACING && !g.flash_ms);
        assert(g.speed >= last_speed && g.speed <= 15200);
        assert(g.lane >= -LANE_STEP && g.lane <= LANE_STEP);
        last_speed = g.speed;
        unsigned passed = g.serial - TRACK_ROWS + (g.track[0].passed ? 1 : 0);
        if (passed != completed) {
            ++kinds[kind];
            assert(passed == completed + 1);
            completed = passed;
            assert(g.coins == completed * 4);
            for (int j = 1; j < TRACK_ROWS; ++j) {
                int spacing = g.track[j].z - g.track[j-1].z;
                assert(spacing >= 16000 && spacing < 19600);
                check_row(&g.track[j], g.track[j-1].route);
            }
        }
    }
    assert(completed == 200 && kinds[LOW] && kinds[HIGH] && kinds[CLEAR]);
    assert(g.meters > 3000 && g.speed == 15200 && g.shield);
}

int main(void)
{
    controls();
    trajectory();
    hazards();
    shield_and_retry();
    for (uint32_t seed = 1; seed <= 16; ++seed) {
        follow_route(seed * 99991u, true);
        follow_route(seed * 99991u, false);
    }
    puts("Runner: controls, hazards and recovery passed; 6400 rows, 25600 coins");
    return 0;
}
