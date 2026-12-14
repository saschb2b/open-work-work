#ifdef BZ_TESTS
/* #969. Reuse t_move_overtake_yield.c's issued point orders and scheduler on a flat map. */
#include "test.h"
#include "t_utils.h"
#include "t_move_overtake_yield.h"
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
