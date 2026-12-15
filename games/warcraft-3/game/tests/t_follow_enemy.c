#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

void G_RunEntities(void);

/* follow-enemy.j lanes 0 and 2. Both Footmen stop 163 apart in 1.29.2, then
 * follow to 357 when the target walks away. A weapon must not turn Move into Attack. */
static void fe_follow(bool armed) {
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.constants.followRange = 300;
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    edict_t *u = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, 0);
    edict_t *target = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, -268);
    u->s.player = 0;
    target->s.player = 1;
    u->collision = target->collision = 31;
    u->unitinfo.MoveSpeed = 270;
    u->unitinfo.TurnSpeed = 0.6f;
    u->think = monster_think;
    u->movetype = MOVETYPE_STEP;
    u->s.model = target->s.model = 1;
    u->facing = DEG2RAD(270.0f);
    u->unit_state->attack1.cooldown = 1.35f;
    u->unit_state->attack1.damageBase = 11;
    u->unit_state->attack1.type = ATK_NORMAL;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    target->targtype = TARG_GROUND;
    if (!armed) u->data.UnitWeapons = NULL;
    T_ASSERT(unit_issuetargetorder(u, armed ? "move" : "smart", target));
    FOR_LOOP(i, 60) {
        if (i == 20) {
            T_FEQ(Vector2_distance(&u->s.origin2, &target->s.origin2), 163, 8.1f);
            target->s.origin2.y -= 600;
        }
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_FEQ(Vector2_distance(&u->s.origin2, &target->s.origin2), 357, 8.1f);
    T_EQ(G_GetCurrentOrderId(u), armed ? 851986u : 851971u);
    T_ASSERT(u->orders->follow_target == target);
    reset_entities();
}

TEST(wc3_follow_enemy, armed_move_keeps_following) {
    fe_follow(true);
}

TEST(wc3_follow_enemy, unarmed_smart_keeps_following) {
    fe_follow(false);
}
#endif
