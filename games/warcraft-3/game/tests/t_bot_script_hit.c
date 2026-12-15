#ifdef BZ_TESTS
#include "t_utils.h"

void bhh_secondary(void (*hit)(edict_t *, edict_t *, edict_t *));

/* Use the real native on the threshold-crossing and already wounded Paladins from the secondary hit fixture. */
static void bsh_script_hit(edict_t *foe, edict_t *primary, edict_t *hero) {
    (void)primary;
    T_EQ(foe->s.player, 1);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit src\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(1), null)\n"
        "  set src = FirstOfGroup(g)\n"
        "  call GroupClear(g)\n"
        "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 30.0, null)\n"
        "  call UnitDamageTarget(src, FirstOfGroup(g), 20.0, false, false, ConvertAttackType(5), null, null)\n"
        "endfunction\n"));
    T_EQ(hero->hurt_time, level.time);
}

TEST(wc3_bot_script_hit, hostile_target_damage_checks_life_before_damage) {
    bhh_secondary(bsh_script_hit);
}
#endif
