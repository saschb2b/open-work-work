#ifdef BZ_TESTS
/*
 * t_move_cell_wait.c — #1608: two walkers crossing at a right angle: one waits 0.15 s, neither leaves its line.
 *
 * 1.29.2, tools/parity/probes/ally-boxed-side.j scene X: two Shades of collision 0 and no Ghost at speed 350, one from
 * (256,0) east to (1024,0), the other from (512,-256) north to (512,512). The east-bound one stood at x 487 from 0.69
 * to 0.84 s while the other crossed its line, then walked on; both kept their lines (y 0, x 512) to the unit. Open Work
 * Work stood the east-bound one 0.57 s and more (the stand-aside of move-yield.md) and slid the other 18 aside.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define MCW_SPEED 350.0f // world units a second; ally-boxed-side.j's SetUnitMoveSpeed
#define MCW_TICKS 15 // simulation ticks watched; both have crossed by 1.1 s in 1.29.2

/* A unit of collision 0 on (x, y) facing `facing` degrees, ordered to (gx, gy). */
static edict_t *mcw_walker(float x, float y, float facing, float gx, float gy) {
    char src[192];
    edict_t *u = NULL;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "call CreateUnit(Player(0),'hfoo',%.1f,%.1f,%.1f)\nendfunction\n", x, y, facing);
    T_ASSERT(run_test_jass(src));
    FOR_LOOP(j, globals.num_edicts)
        if (g_edicts[j].inuse && g_edicts[j].class_id == MAKEFOURCC('h','f','o','o') && !g_edicts[j].movement)
            u = &g_edicts[j];
    T_NOT_NULL(u);
    if (!u) return NULL;
    u->collision = 0;
    u->unitinfo.MoveSpeed = MCW_SPEED;
    u->s.origin2 = MAKE(vec2_t, x, y);
    gi.LinkEntity(u);
    T_ASSERT(unit_issueorder(u, "move", &MAKE(vec2_t, gx, gy)));
    return u;
}

TEST(wc3_move_cell_wait, a_walker_crossing_waits_a_moment_and_neither_leaves_its_line) {
    enum { SIDE = 256 };
    static uint8_t cells[SIDE * SIDE];
    int stood = 0, longest = 0;
    float drift = 0;
    memset(cells, 0, sizeof(cells));
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-4096, -4096}, .max = {4096, 4096}));
    gi.ClearWorld();
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    edict_t *east = mcw_walker(256, 0, 0, 1024, 0), *north = mcw_walker(512, -256, 90, 512, 512);
    if (!east || !north) return;
    FOR_LOOP(tick, MCW_TICKS) {
        vec2_t const e = east->s.origin2, n = north->s.origin2;
        level.time += FRAMETIME;
        globals.RunFrame();
        bool const still = Vector2_distance(&e, &east->s.origin2) < 0.5f || Vector2_distance(&n, &north->s.origin2) < 0.5f;
        stood = still ? stood + 1 : 0, longest = MAX(longest, stood);
        drift = MAX(drift, MAX(fabsf(east->s.origin2.y), fabsf(north->s.origin2.x - 512)));
    }
    /* 1.29.2: 0.15 s, one or two ticks; the stand-aside's 0.5 s would be five. */
    fprintf(stderr, "crossing wait %d ticks, maximum drift %.2f\n", longest, drift);
    T_ASSERT(longest >= 1 && longest <= 2);
    T_ASSERT(drift < 4.0f);
    /* 1.5 s at 350 is 525; both are on their way past the crossing, less two ticks' wait. */
    T_ASSERT(east->s.origin2.x > 256 + 400.0f && north->s.origin2.y > -256 + 400.0f);
    reset_entities();
    setup_test_world();
}
#endif
