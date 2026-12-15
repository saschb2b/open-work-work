#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

void G_RunEntities(void);

/* Two Footmen facing south with retail collision and an explicit speed for the follower. */
static edict_t *fc_pair(float distance, float speed) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    game.constants.followRange = 300;
    edict_t *u = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, 0);
    edict_t *mate = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, -distance);
    u->s.player = mate->s.player = 0;
    u->collision = mate->collision = 31;
    u->unitinfo.MoveSpeed = speed;
    u->unitinfo.TurnSpeed = 0.6f;
    u->think = monster_think;
    u->movetype = MOVETYPE_STEP;
    u->s.model = mate->s.model = 1;
    u->facing = DEG2RAD(270.0f);
    order_follow(u, mate);
    return u;
}

/* follow-cross.j (#1635): while the mate walks east, retail walks due south until the first half-second look. */
TEST(wc3_follow_cross, turns_only_after_the_next_look) {
    edict_t *u = fc_pair(800, 270), *mate = u->goalentity;
    for (int i = 1; i <= 9; i++) {
        mate->s.origin2.x = i * 27;
        level.time += FRAMETIME;
        G_RunEntities();
        if (i == 4) {
            T_ASSERT(u->s.origin2.y < -75);
            T_ASSERT(fabsf(u->s.origin2.x) < 1);
        }
    }
    T_ASSERT(u->s.origin2.x > 10);
    T_ASSERT(u->goalentity == mate);
}

/* f3: at the first look the mate is 398 south. Retail covers 211, then stands even as the mate ends at 409. */
TEST(wc3_follow_cross, a_walk_in_keeps_its_starting_gap) {
    edict_t *u = fc_pair(320, 150), *mate = u->goalentity;
    for (int i = 1; i <= 20; i++) {
        if (i == 5) mate->s.origin2.y = -398;
        if (i == 6) mate->s.origin2.y = -409;
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_FEQ(u->s.origin2.y, -211.0f, 4.5f);
    T_ASSERT(!u->movement);
}
#endif
