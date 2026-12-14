/*
 * t_buff_ability_level.c - GetUnitAbilityLevel on a buff answers 1 whatever the rank of the ability that cast it
 * (#886). 1.29.2 read 1 for Wind Walk's BOwk at rank 3, for Devotion, Endurance, Unholy and Thorns Aura at rank 3 on
 * the hero and a Footman beside it, Brilliance Aura at rank 2 and Frost Armor at rank 3
 * (tools/parity/probes/buff-level.j); this returned the rank. docs/games/warcraft-3/custom-map-script-contracts.md#jass
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

TEST(wc3_buff_ability_level, a_buff_of_a_rank_three_ability_reads_one) {
    edict_t *unit = NULL;
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n  unit target = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set target = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'BOwk') == 1, \"BOwk \" + I2S(GetUnitAbilityLevel(target, 'BOwk')))\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'BHad') == 1, \"BHad \" + I2S(GetUnitAbilityLevel(target, 'BHad')))\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'BUau') == 0, \"no BUau\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;
    T_NOT_NULL(S_SpellApplyTimedStatus(unit, "BOwk", 3, 10.0f));
    T_NOT_NULL(S_SpellApplyTimedStatus(unit, "BHad", 3, 10.0f));
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
