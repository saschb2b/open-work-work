#ifdef BZ_TESTS
/* #1149. Direct attack on a moving Peasant, then displacements after EVENT_UNIT_ATTACKED.
 * The fixture has no Rock Golem. Use its measured weapon profile and collision on a Footman. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

static void melee_reach(float buffer, float x, float dy, bool hits) {
    edict_t *a = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, 0);
    edict_t *v = make_combat_unit(MAKEFOURCC('h','p','e','a'), 220, 120, 0);
    unitAttack_t *attack = &a->unit_state->attack1;
    a->collision = 32;
    v->collision = 16;
    v->targtype = TARG_GROUND;
    attack->type = ATK_NORMAL;
    attack->weapon = WPN_NORMAL;
    attack->targetsAllowed = WC3_TARGET_FLAG_GROUND;
    attack->range = 100;
    attack->rangeBuffer = buffer;
    attack->damagePoint = 0.3f;
    attack->cooldown = 1.35f;
    attack->damageBase = 45;
    order_attack(a, v);
    a->currentmove->think(a);
    T_STREQ(a->currentmove->animation, "attack");
    FOR_LOOP(i, 3) {
        v->s.origin2 = MAKE(vec2_t, x, (i + 1) * dy);
        level.time += FRAMETIME;
        a->currentmove->think(a);
        if (i < 2) T_FEQ(v->health.value, 220, 0.001f);
    }
    T_ASSERT((v->health.value < 220) == hits);
}

TEST(wc3_melee_reach, crossing_the_shore_during_the_swing) {
    /* A Peasant at speed 190 crosses the base range during a 300 ms swing. */
    melee_reach(250, 140, 19, true);
}

TEST(wc3_melee_reach, a_pending_swing_uses_the_authored_buffer) {
    /* Move the target on the first tick of the windup. The last hit follows RngBuff1. */
    melee_reach(250, 380, 0, true);
    melee_reach(250, 400, 0, false);
    melee_reach(100, 240, 0, true);
    melee_reach(100, 260, 0, false);
    melee_reach(0, 140, 0, true);
    melee_reach(0, 160, 0, false);
}
#endif
