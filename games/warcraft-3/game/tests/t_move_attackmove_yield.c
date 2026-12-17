#ifdef BZ_TESTS
/*
 * t_move_attackmove_yield.c — attack-move walkers participate in move-yield and exact
 * region-crossing steps just like plain Move walkers (#2738, Legion TD Crabs at the turn).
 */
#include "t_move_overtake_yield.h"

TEST(wc3_move_attackmove_yield, faster_attack_mover_overtaking_slower_one_makes_it_yield) {
    oyUnit_t const pair[] = {
        { "hfoo", 200, 0, 0, 0, 150, 31 },
        { "hfoo", 0, 0, 0, 0, 350, 31 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    FOR_LOOP(i, 2) T_ASSERT(unit_issueorder(ents[i], "attack", &MAKE(vec2_t, 1800, 0)));
    bool yielded = false;
    FOR_LOOP(tick, 40) {
        oy_frame();
        if (ents[0]->movement && ents[0]->movement->yield_until > level.time) yielded = true;
    }
    T_ASSERT(yielded);
    reset_entities();
    setup_test_world();
}

#endif
