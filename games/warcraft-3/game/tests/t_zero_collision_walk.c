#ifdef BZ_TESTS
/*
 * t_zero_collision_walk.c — walkers of collision 0 and no Ghost meet each other as other walkers do, as in 1.29.2
 * (issue #969, docs/games/warcraft-3/unit-placement-cells.md, tools/parity/probes/zero-collision-crowd.j).
 *
 * Measured in 1.29.2 on a flat map, Shades of collision 0 with their abilities cleared, each ordered on its own at
 * a move speed of 350: of two walking head-on on one line, or on lines up to 24 apart, one stood 0.5 to 0.6 s while
 * the other stepped round it; on lines 28 to 48 apart neither stopped. A Shade slowed to 150 and overtaken by another
 * stood 0.6 s. A Shade walking through an idle one went straight through, 14 from its centre. Open Work Work's
 * walkers of collision 0 went through each other, so Wintermaul's waves never crowded in their lanes.
 *
 * Covered through unit_issueorder "move" point orders and the real G_RunFrame scheduler.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define ZW_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk
#define ZW_TICKS 60 // ticks of 100 ms; 6 s, past both walkers' arrival (1024 at 350 takes 2.9 s)
#define ZW_STILL 1.0f // world units; less movement in a tick than this is standing
#define ZW_PAUSE_MIN 4 // ticks; 1.29.2's Shades stood 0.6 to 0.7 s, the probe logs every 0.1 s
#define ZW_PAUSE_MAX 8 // ticks; one pause, not a stall
#define ZW_END 60.0f // world units; a unit this close to its point has arrived, and standing there is no pause

typedef struct {
    float x, y;         // start, world units
    float dx, dy;       // point it is ordered to, world units; (0, 0) leaves it idle
    float speed;        // UnitBalance speed
} zwUnit_t;

/* What a scene showed: each walker's longest stand on the way (ticks) and how near the two came (world units). */
typedef struct {
    int stood[2];
    float closest;
} zwResult_t;

static uint8_t zw_cells[ZW_CELLS * ZW_CELLS];

static void zw_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Two Footmen of collision 0 (the fixture has no Shade; a Footman has no Ghost either) played ZW_TICKS. */
static zwResult_t zw_scene(zwUnit_t const *u) {
    zwResult_t res = { { 0, 0 }, 1e9f };
    edict_t *ents[2] = { NULL, NULL };
    char src[512];
    reset_entities();
    setup_test_world();
    memset(zw_cells, 0, sizeof(zw_cells));
    CM_SetupTestPathmap(ZW_CELLS, ZW_CELLS, zw_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-ZW_CELLS * 16.0f, -ZW_CELLS * 16.0f},
                                          .max = {ZW_CELLS * 16.0f, ZW_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    FOR_LOOP(i, 2) {
        snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
                 "  call CreateUnit(Player(0), 'hfoo', %.1f, %.1f, 0.0)\nendfunction\n", u[i].x, u[i].y);
        T_ASSERT(run_test_jass(src));
        FOR_LOOP(e, globals.num_edicts)
            if (g_edicts[e].inuse && g_edicts[e].class_id == MAKEFOURCC('h','f','o','o') && &g_edicts[e] != ents[0])
                ents[i] = &g_edicts[e];
        T_NOT_NULL(ents[i]);
        if (!ents[i]) return res;
        ents[i]->unitinfo.MoveSpeed = u[i].speed, ents[i]->collision = 0.0f;
        /* CreateUnit keeps the second off the first's cell; put it back where the scene has it, facing its point as
         * the probe's Shades faced theirs before they walked */
        ents[i]->s.origin2 = MAKE(vec2_t, u[i].x, u[i].y);
        ents[i]->s.angle = (u[i].dx || u[i].dy) ? atan2f(u[i].dy - u[i].y, u[i].dx - u[i].x) : 0.0f;
        gi.LinkEntity(ents[i]);
    }
    FOR_LOOP(i, 2)
        if (u[i].dx || u[i].dy)
            T_ASSERT(unit_issueorder(ents[i], "move", &MAKE(vec2_t, u[i].dx, u[i].dy)));
    vec2_t last[2] = { ents[0]->s.origin2, ents[1]->s.origin2 };
    int run[2] = { 0, 0 };
    FOR_LOOP(tick, ZW_TICKS) {
        zw_frame();
        FOR_LOOP(i, 2) {
            vec2_t const goal = { u[i].dx, u[i].dy };
            bool const still = (u[i].dx || u[i].dy) && tick > 0 &&
                Vector2_distance(&ents[i]->s.origin2, &last[i]) < ZW_STILL &&
                Vector2_distance(&ents[i]->s.origin2, &goal) > ZW_END;
            run[i] = still ? run[i] + 1 : 0, res.stood[i] = MAX(res.stood[i], run[i]);
            last[i] = ents[i]->s.origin2;
        }
        res.closest = MIN(res.closest, Vector2_distance(&ents[0]->s.origin2, &ents[1]->s.origin2));
    }
    fprintf(stderr, "wc3_zero_collision_walk: stood %d and %d ticks, closest %.1f\n", res.stood[0], res.stood[1],
            res.closest);
    return res;
}

/* B0: head-on on one line; 1.29.2's west-bound Shade stood 0.7 s while the other stepped 6 aside round it. */
TEST(wc3_zero_collision_walk, of_two_walking_head_on_one_stands_while_the_other_steps_round) {
    zwUnit_t const u[] = { { -512.0f, 0.0f, 512.0f, 0.0f, 350.0f }, { 512.0f, 0.0f, -512.0f, 0.0f, 350.0f } };
    zwResult_t const r = zw_scene(u);
    T_ASSERT(MAX(r.stood[0], r.stood[1]) >= ZW_PAUSE_MIN && MAX(r.stood[0], r.stood[1]) <= ZW_PAUSE_MAX);
    T_ASSERT(MIN(r.stood[0], r.stood[1]) <= 1);
}

/* B24: the lines 24 apart still meet; 1.29.2's west-bound Shade stood 0.6 s (on lines 16 and 20 apart 0.5 s). */
TEST(wc3_zero_collision_walk, lines_24_apart_still_meet) {
    zwUnit_t const u[] = { { -512.0f, 0.0f, 512.0f, 0.0f, 350.0f }, { 512.0f, 24.0f, -512.0f, 24.0f, 350.0f } };
    zwResult_t const r = zw_scene(u);
    T_ASSERT(MAX(r.stood[0], r.stood[1]) >= ZW_PAUSE_MIN && MAX(r.stood[0], r.stood[1]) <= ZW_PAUSE_MAX);
    T_ASSERT(MIN(r.stood[0], r.stood[1]) <= 1);
}

/* B28: lines 28 or more apart pass; in 1.29.2 neither stood. */
TEST(wc3_zero_collision_walk, lines_28_apart_pass_without_a_stop) {
    zwUnit_t const u[] = { { -512.0f, 0.0f, 512.0f, 0.0f, 350.0f }, { 512.0f, 28.0f, -512.0f, 28.0f, 350.0f } };
    zwResult_t const r = zw_scene(u);
    T_ASSERT(r.stood[0] <= 1 && r.stood[1] <= 1);
}

/* O: a Shade slowed to 150, 256 ahead of one at 350 on its line; 1.29.2's slow one stood 0.6 s, the fast never. */
TEST(wc3_zero_collision_walk, an_overtaken_walker_stands) {
    zwUnit_t const u[] = { { -256.0f, 0.0f, 512.0f, 0.0f, 150.0f }, { -512.0f, 0.0f, 512.0f, 0.0f, 350.0f } };
    zwResult_t const r = zw_scene(u);
    T_ASSERT(r.stood[0] >= ZW_PAUSE_MIN && r.stood[0] <= ZW_PAUSE_MAX);
    T_ASSERT(r.stood[1] <= 1);
}

/* A: an idle unit of collision 0 is no obstacle; 1.29.2's walker went straight through it, 14 from its centre. */
TEST(wc3_zero_collision_walk, an_idle_one_is_walked_through) {
    zwUnit_t const u[] = { { 0.0f, 0.0f, 0.0f, 0.0f, 350.0f }, { -512.0f, 0.0f, 512.0f, 0.0f, 350.0f } };
    zwResult_t const r = zw_scene(u);
    T_ASSERT(r.stood[1] <= 1);
    T_ASSERT(r.closest < 16.0f);
}
#endif
