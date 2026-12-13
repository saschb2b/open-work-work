#ifdef BZ_TESTS
/* #969. Reuse t_move_overtake_yield.c's issued point orders and scheduler on a flat map. */
#include "test.h"
#include "../g_local.h"

TEST(wc3_zero_collision_column, a_fast_pass_starts_closer) {
    /* move-yield-gap.j: lead at 150, rear at 350. Last moving gaps 47, 41, 42, 50 and 36. */
    for (int gap = 256; gap <= 288; gap += 8)
        T_FEQ(mya_gap(gap, 0, 350), 43, 10);
}

/* A walker in the destination cell holds it against arrival, even when it can be walked through. */
TEST(wc3_zero_collision_column, an_occupied_cell_changes_the_stop) {
    static UnitAbilities_t const locust = { .abilList = "Aloc" };
    for (int i = 0; i < 7; i++) {
        float const x = (i % 5) * 8;
        oyUnit_t const pair[] = {
            { "hfoo", 0, 16, 0, 0, 200, 0 },
            { "hfoo", -1024, 16, x, 16, 200, 0 },
        };
        edict_t *ents[2];
        if (!oy_setup(pair, ents)) return;
        if (i == 5) ents[0]->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
        if (i == 6) ents[0]->data.UnitAbilities = &locust;
        FOR_LOOP(tick, 80) oy_frame();
        T_NULL(ents[1]->movement);
        /* zero-collision-columns.j: -28 for x 0..24, 34 for x 32. Ghost and Locust leave the goal free. */
        T_FEQ(ents[1]->s.origin2.x, i < 4 ? -28 : x, 16);
    }
}

TEST(wc3_zero_collision_column, close_followers_change_lane) {
    for (int gap = 32; gap <= 64; gap += 4) {
        oyUnit_t const pair[] = {
            { "hfoo", -1024 + gap, 16, 1008, 16, 200, 0 },
            { "hfoo", -1024, 16, 1008, 16, 200, 0 },
        };
        edict_t *ents[2];
        if (!oy_setup(pair, ents)) return;
        FOR_LOOP(tick, 7) oy_frame();
        T_ASSERT(fabsf(ents[1]->s.origin2.y - 16) >= 16);
        FOR_LOOP(tick, 140) oy_frame();
        T_NULL(ents[0]->movement);
        T_NULL(ents[1]->movement);
        T_ASSERT(Vector2_distance(&ents[0]->s.origin2, &ents[1]->s.origin2) >= 16);
    }
}

/* zero-collision-crowd.j D, translated to the fixture map. Spawn all 35 at one point before any step. */
static bool zcc_wave(edict_t **units, vec2_t start, vec2_t goal, bool centered) {
    static uint8_t cells[256 * 256];
    int const width = centered ? 256 : OY_CELLS;
    float const half = width * 16;
    char script[256];
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n"
             "call CreateUnit(Player(0),'hfoo',%.1f,%.1f,0.)\nendfunction\n", start.x, start.y);
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    CM_SetupTestPathmap(width, width, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-half, -half}, .max = {half, half}));
    gi.ClearWorld();
    /* The timer issues its orders before the walk pass at 2000 ms. oy_frame advances first. */
    level.time = centered ? 2000 - FRAMETIME : 1000;
    FOR_LOOP(i, 35) {
        T_ASSERT(run_test_jass(script));
        edict_t *u = NULL;
        FOR_LOOP(j, globals.num_edicts)
            if (g_edicts[j].inuse && g_edicts[j].class_id == MAKEFOURCC('h','f','o','o') && !g_edicts[j].movement)
                u = &g_edicts[j];
        T_NOT_NULL(u);
        if (!u) return false;
        units[i] = u;
        u->collision = 0;
        u->unitinfo.MoveSpeed = 350;
        if (centered) {
            u->unitinfo.TurnSpeed = 0.6f;
            u->unitinfo.PropWindow = DEG2RAD(61);
        }
        T_ASSERT(G_FindUnitUnstuckPosition(u, &start, &u->s.origin2));
        gi.LinkEntity(u);
        T_ASSERT(unit_issueorder(u, "move", &goal));
    }
    return true;
}

TEST(wc3_zero_collision_column, a_wave_stops_in_35_distinct_cells) {
    edict_t *units[35];
    vec2_t const start = { -1280, 0 }, goal = { 1280, 0 };
    if (!zcc_wave(units, start, goal, false)) return;
    FOR_LOOP(tick, 40) oy_frame();
    int passed = 0;
    FOR_LOOP(i, 35)
        if (units[i]->s.origin2.x > start.x + 1150) passed++;
    /* Retail median after four seconds walking was 1026. */
    T_ASSERT(passed < 18);
    FOR_LOOP(tick, 210) oy_frame();
    FOR_LOOP(i, 35) {
        vec2_t const *p = &units[i]->s.origin2;
        T_NULL(units[i]->movement);
        T_ASSERT(Vector2_distance(p, &goal) < 160);
        FOR_LOOP(j, i) {
            vec2_t const *q = &units[j]->s.origin2;
            T_ASSERT(floorf(p->x / 32) != floorf(q->x / 32) || floorf(p->y / 32) != floorf(q->y / 32));
        }
    }
}
#endif
