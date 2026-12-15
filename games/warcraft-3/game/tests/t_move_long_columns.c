#ifdef BZ_TESTS
/* #1430. Two walkers heading east have the same off-axis opening ahead.
 * The first part of either shortest path can stay on its original row. */
#include "test.h"
#include "t_move_overtake_yield.h"

static void long_columns(float side, bool shared) {
    oyUnit_t const pair[] = {
        { "hfoo", -2000, -128, 2000, -128, 200, 0 },
        { "hfoo", -2000, 128, 2000, shared ? -128 : 128, 200, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    FOR_LOOP(y, OY_CELLS)
        if (side * (y * 32.0f + 16 - 2560) < 512)
            oy_cells[y * OY_CELLS + 112] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(OY_CELLS, OY_CELLS, oy_cells);
    FOR_LOOP(tick, 65) oy_frame();
    FOR_LOOP(i, 2) {
        vec2_t const p = ents[i]->s.origin2;
        fprintf(stderr, "column %.0f shared %d at %.1f %.1f\n", side, shared, p.x, p.y);
        T_ASSERT(p.x > -900);
        T_FEQ(p.y, pair[i].y, 1);
    }
    FOR_LOOP(tick, 230) oy_frame();
    FOR_LOOP(i, 2) {
        T_NULL(ents[i]->movement);
        T_FEQ(ents[i]->s.origin2.x, pair[i].dx, 64);
        T_FEQ(ents[i]->s.origin2.y, pair[i].dy, 64);
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_long_columns, separate_goals_keep_rows_until_the_turn) { long_columns(1, false); }
TEST(wc3_move_long_columns, shared_goal_keeps_rows_until_the_turn) { long_columns(-1, true); }

/* #1430's southbound start and destination with a controlled off-axis
 * opening at y -1000. No other walker can influence the approach. */
TEST(wc3_move_long_columns, lone_walker_turns_late_for_a_western_gap) {
    enum { SIDE = 320 };
    static uint8_t cells[SIDE * SIDE];
    edict_t *u = NULL;
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(x, SIDE)
        if (x < 30 || x >= 34) cells[128 * SIDE + x] = CM_PATHING_UNWALKABLE;
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-5120, -5120}, .max = {5120, 5120}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "call CreateUnit(Player(0),'hfoo',-3600.,4641.,270.)\nendfunction\n"));
    FILTER_EDICTS(e, e->inuse && e->class_id == MAKEFOURCC('h','f','o','o')) u = e;
    T_NOT_NULL(u);
    if (!u) return;
    u->unitinfo.MoveSpeed = 200;
    u->collision = 0;
    T_ASSERT(unit_issueorder(u, "move", &MAKE(vec2_t, -3584, -3792)));
    FOR_LOOP(tick, 220) oy_frame();
    T_ASSERT(u->s.origin2.y < 645);
    T_FEQ(u->s.origin2.x, -3600, 1);
    FOR_LOOP(tick, 260) oy_frame();
    T_NULL(u->movement);
    T_FEQ(u->s.origin2.x, -3584, 32);
    T_FEQ(u->s.origin2.y, -3792, 32);
    reset_entities();
    setup_test_world();
}
#endif
