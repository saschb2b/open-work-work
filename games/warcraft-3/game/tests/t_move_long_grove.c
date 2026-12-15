#ifdef BZ_TESTS
/* #2732. On Battle Tanks' 512-cell map a light tank waited over 1.5 s before moving
 * from the middle to the right lane. Retail was 143 units along at the first half-second. */
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

TEST(wc3_move_long_grove, long_move_past_trees_starts_before_the_field_is_complete) {
    enum { SIDE = 512 };
    static uint8_t cells[SIDE * SIDE];
    edict_t *u;
    vec2_t const start = { -16, -432 }, goal = { 5232, -1600 };
    if (!msr_setup(1, 25, &u)) return;
    memset(cells, 0, sizeof(cells));
    /* Two groves across the diagonal, the far one more than 48 cells from the start. */
    for (int x = 278; x < 404; x += 108)
        for (int y = 202; y < 238; y++)
            memset(&cells[y * SIDE + x], CM_PATHING_UNWALKABLE, 6);
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-8192, -8192}, .max = {8192, 8192}));
    gi.ClearWorld();
    u->s.origin2 = start;
    u->facing = 0;
    u->unitinfo.MoveSpeed = 300;
    gi.LinkEntity(u);
    T_ASSERT(!CM_LineIsWalkableForRadius(&start, &goal, u->collision));
    T_ASSERT(unit_issueorder(u, "move", &goal));
    FOR_LOOP(i, 5) oy_frame();
    T_ASSERT(Vector2_distance(&u->s.origin2, &start) > 100);
    FOR_LOOP(i, 240) {
        if (!u->movement) break;
        vec2_t const old = u->s.origin2;
        oy_frame();
        T_ASSERT(CM_LineIsWalkableForRadius(&old, &u->s.origin2, u->collision));
    }
    T_ASSERT(Vector2_distance(&u->s.origin2, &goal) < 48);
    reset_entities();
    setup_test_world();
}
#endif
