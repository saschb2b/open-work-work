#ifdef BZ_TESTS
/*
 * t_unit_ability_mana_cost.c - BlzSetUnitAbilityManaCost (#1509). 1.29.2 sets one rank of one unit's ability, 1-based:
 * after a set of 10 at level 0 and 20 at level 1, a Sorceress's Storm Bolt read 0, 20 and 75 at levels 0, 1 and 2 and
 * its rank 1 cast spent 20 mana (tools/parity/probes/blz-ability-levels.j, first version). The native was missing: a
 * map calling it stopped its thread.
 */
#include "t_utils.h"

#define UMC_LIGHT MAKEFOURCC('A', 'H', 'h', 'b')

/* The Footman at x; the script places its two 64 apart. */
static edict_t *umc_footman(float x) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && fabsf(ent->s.origin2.x - x) < 1.0f) return ent;
    }
    return NULL;
}

TEST(wc3_unit_ability_mana_cost, sets_one_rank_of_one_unit) {
    edict_t *unit;
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    local unit b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "    call UnitAddAbility(a, 'AHhb')\n"
        "    call UnitAddAbility(b, 'AHhb')\n"
        "    call BlzSetUnitAbilityManaCost(a, 'AHhb', 0, 10)\n"
        "    call BlzSetUnitAbilityManaCost(a, 'AHhb', 1, 20)\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(a, 'AHhb', 1) == 20, \"set level 1\")\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(a, 'AHhb', 0) == 0, \"level 0 is no level\")\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(a, 'AHhb', 2) == BlzGetAbilityManaCost('AHhb', 2), \"level 2\")\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(b, 'AHhb', 1) == BlzGetAbilityManaCost('AHhb', 1), \"other unit\")\n"
        "    call BJassAssert(BlzGetAbilityManaCost('AHhb', 1) != 20, \"type data\")\n"
        "endfunction\n"));
    unit = umc_footman(0.0f);
    T_NOT_NULL(unit);
    if (!unit) return;
    /* A rank 1 cast pays the set cost: 15 mana is short of it, 25 leaves 5. */
    unit->mana.value = 15.0f;
    T_ASSERT(!S_SpellCanPay(unit, UMC_LIGHT, 1));
    unit->mana.value = 25.0f;
    T_ASSERT(S_SpellSpendMana(unit, UMC_LIGHT, 1));
    T_FEQ(unit->mana.value, 5.0f, 0.001f);
    /* A cooldown set on the same rank keeps the cost, and the reverse. */
    T_ASSERT(S_SpellSetUnitCooldown(unit, UMC_LIGHT, 1, 3.5f));
    T_FEQ(S_SpellUnitCost(unit, UMC_LIGHT, 1), 20.0f, 0.001f);
    T_FEQ(S_SpellUnitCooldown(unit, UMC_LIGHT, 1), 3.5f, 0.001f);
    T_FEQ(S_SpellUnitCooldown(unit, UMC_LIGHT, 2), S_SpellNumber(UMC_LIGHT, ABILITY_NUMBER_COOLDOWN, 2), 0.001f);
}

/* The set cost is unit state a load keeps, and it leaves with the ability. */
TEST(wc3_unit_ability_mana_cost, round_trips_and_leaves_with_the_ability) {
    cstring_t filename = Test_TempPath("save-unit-mana-cost.bin");
    edict_t *unit;
    int index;
    reset_entities(); setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    index = (int)(unit - g_edicts);
    T_ASSERT(G_ActorAddSkill(unit, UMC_LIGHT));
    T_ASSERT(S_SpellSetUnitCost(unit, UMC_LIGHT, 1, 20));
    T_ASSERT(WriteGame(filename));
    S_SpellForgetUnitCooldowns(unit, UMC_LIGHT);
    T_ASSERT(ReadGame(filename));
    unit = g_edicts + index;
    T_FEQ(S_SpellUnitCost(unit, UMC_LIGHT, 1), 20.0f, 0.001f);
    T_ASSERT(G_ActorRemoveSkill(unit, UMC_LIGHT));
    T_FEQ(S_SpellUnitCost(unit, UMC_LIGHT, 1), S_SpellNumber(UMC_LIGHT, ABILITY_NUMBER_COST, 1), 0.001f);
    remove(filename);
}
#endif
