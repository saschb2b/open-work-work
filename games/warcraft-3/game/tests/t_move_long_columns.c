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

/* Measured in 1.29.2 (td_mm.txt, GREEN TD #2737): on flat open ground with no obstacle in the way, a
 * zero-collision walker ordered from (112, 2000) to (64, -592) walks straight south at x=112 instead
 * of drifting diagonally inward toward x=64 from the start. */
TEST(wc3_move_long_columns, open_ground_long_walk_keeps_straight_column) {
    oyUnit_t const pair[] = {
        { "hfoo", 112, 2000, 64, -592, 400, 0 },
        { "hfoo", -144, 2000, -64, -592, 400, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    FOR_LOOP(i, 2) ents[i]->facing = -(float)M_PI * 0.5f;
    FOR_LOOP(tick, 30) oy_frame();
    T_ASSERT(ents[0]->s.origin2.y < 1000.0f);
    T_FEQ(ents[0]->s.origin2.x, 112.0f, 1.0f);
    T_FEQ(ents[1]->s.origin2.x, -144.0f, 1.0f);
    reset_entities();
    setup_test_world();
}

/* The next two columns over start on even cells. At 2.5 seconds the lone walkers in 1.29.2
 * were at (-80.27,1016.50) and (175.73,1016.50). The latter first moves AWAY from its goal. */
TEST(wc3_move_long_columns, open_ground_aims_at_the_middle_of_each_lane_then_returns_to_the_click) {
    oyUnit_t const pair[] = {
        { "hfoo", -112, 2000, -64, -592, 400, 0 },
        { "hfoo", 144, 2000, 64, -592, 400, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    FOR_LOOP(i, 2) ents[i]->facing = -(float)M_PI * 0.5f;
    FOR_LOOP(tick, 25) oy_frame();
    T_FEQ(ents[0]->s.origin2.x, -80, 1);
    T_FEQ(ents[1]->s.origin2.x, 176, 1);
    FOR_LOOP(tick, 15) oy_frame();
    T_FEQ(ents[0]->s.origin2.x, -80, 1);
    T_FEQ(ents[1]->s.origin2.x, 176, 1);
    FOR_LOOP(tick, 35) oy_frame();
    FOR_LOOP(i, 2) {
        T_NULL(ents[i]->movement);
        T_FEQ(ents[i]->s.origin2.x, pair[i].dx, 16);
        T_FEQ(ents[i]->s.origin2.y, pair[i].dy, 16);
    }
    reset_entities();
    setup_test_world();
}

/* The back walker held its row while the front one drifted towards the same
 * intermediate point. Their centres came within 20 without either standing. */
TEST(wc3_move_long_columns, the_next_row_can_pass_before_the_lanes_join) {
    oyUnit_t const pair[] = {
        { "hfoo", -896, 16, 1808, 16, 150, 0 },
        { "hfoo", -1024, 48, 1808, 48, 200, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    FOR_LOOP(tick, 25) oy_frame();
    T_FEQ(ents[0]->s.origin2.x, -524.2f, 2);
    T_FEQ(ents[0]->s.origin2.y, 28.6f, 1);
    T_FEQ(ents[1]->s.origin2.x, -528, 2);
    T_FEQ(ents[1]->s.origin2.y, 48, 1);
    reset_entities();
    setup_test_world();
}

/* td-wave.j walker 2. A free click ends on the last movement update within 16 of it.
 * The collision-zero walker used to snap right to the click, even from the next cell. */
TEST(wc3_move_long_columns, a_clear_lane_stops_on_the_last_movement_update) {
    oyUnit_t const lane[] = {
        { "hfoo", 624, 2000, 576, -592, 400, 0 },
        { "hfoo", 880, 2000, 960, -592, 400, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(lane, ents)) return;
    FOR_LOOP(i, 2) ents[i]->facing = DEG2RAD(270);
    /* A timer gives both orders before the walk pass at 1000 ms. */
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    FOR_LOOP(tick, 4) oy_frame();
    FOR_LOOP(i, 2) T_FEQ(ents[i]->s.origin2.y, 1808, 1);
    FOR_LOOP(tick, 20) oy_frame();
    FOR_LOOP(i, 2) T_FEQ(ents[i]->s.origin2.y, 1016, 1);
    FOR_LOOP(tick, 25) oy_frame();
    FOR_LOOP(i, 2) T_FEQ(ents[i]->s.origin2.y, 20, 1);
    FOR_LOOP(tick, 20) oy_frame();
    T_NULL(ents[0]->movement);
    T_FEQ(ents[0]->s.origin2.x, 577.1f, 2);
    T_FEQ(ents[0]->s.origin2.y, -578, 12);
    T_NULL(ents[1]->movement);
    T_FEQ(ents[1]->s.origin2.x, 959.3f, 2);
    T_FEQ(ents[1]->s.origin2.y, -586.6f, 12);
    reset_entities();
    setup_test_world();
}

/* Paired rows either side of the sector boundary. Both approach the last sector on
 * y=48 in 1.29.2, but the southern walker crosses over only on its second leg. */
TEST(wc3_move_long_columns, a_neighbouring_row_joins_the_destination_sector_on_the_last_turn) {
    oyUnit_t const pair[] = {
        { "hfoo", -2448, -80, 0, 0, 350, 0 },
        { "hfoo", -2448, 560, 0, 512, 350, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    T_ASSERT(unit_issueorder(ents[0], "move", &MAKE(vec2_t, 0, 0)));
    FOR_LOOP(tick, 25) oy_frame();
    T_FEQ(ents[0]->s.origin2.y, -80, 1);
    FOR_LOOP(tick, 30) oy_frame();
    T_FEQ(ents[0]->s.origin2.y, 37.7f, 6);
    T_FEQ(ents[1]->s.origin2.y, 560, 1);
    FOR_LOOP(tick, 25) oy_frame();
    FOR_LOOP(i, 2) T_NULL(ents[i]->movement);
    reset_entities();
    setup_test_world();
}
#endif
