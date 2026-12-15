#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* A scan at 1.000 and a 247 ms draw leave only the 1.260 and 1.290 updates in the third tick. */
static void ics_start(float angle, float facing, float distance) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *u = boulder_unit("Hmkg", 0, 0), *foe = boulder_unit("hfoo", 1, 300);
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    u->unitinfo.TurnSpeed = 0.3f;
    u->unitinfo.PropWindow = DEG2RAD(60);
    u->facing = u->s.angle = angle;
    float const saved = game.constants.reactionDelay;
    game.constants.reactionDelay = 0.25f;
    G_SeedRandom(7);
    G_UnitAcquire(u);
    game.constants.reactionDelay = saved;
    T_EQ(u->orders->react_end, 1247);
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
    T_FEQ(u->facing, facing, 0.001f);
    T_FEQ(u->s.origin2.x, distance, 0.01f);
    T_EQ(G_GetCurrentOrderId(u), 0);
}

TEST(wc3_idle_chase_start, facing_foe) { ics_start(0, 0, 10.8f); }
TEST(wc3_idle_chase_start, two_turns_leave_no_walk_update) { ics_start(1.5f, 0.9f, 0); }
#endif
