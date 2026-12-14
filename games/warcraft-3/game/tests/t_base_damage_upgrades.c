/*
 * t_base_damage_upgrades.c -- BlzGetUnitBaseDamage counts the player's damage upgrades (#1804). 1.29.2 measured with
 * tools/parity/probes/combat-upgrades.j: an Archer reads 15 before Marksmanship and 18 after it (+3); ours stayed at
 * 15, though the Archer dealt the upgraded damage. The fixture's Footman has no weapon row, so the script gives it a
 * base of 15 through the Reforged weapon field; the research's +3 goes through the path a damage upgrade takes.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass_reforged(cstring_t src);

TEST(wc3_base_damage_upgrades, base_damage_counts_a_damage_upgrade) {
    edict_t *archer = NULL;

    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit bdu_u = null\n"
        "endglobals\n"
        "function BDU_Upgraded takes nothing returns nothing\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(bdu_u, 1) == 18, \"Marksmanship's +3 counts: 18\")\n"
        "  call BJassAssert(BlzGetUnitWeaponIntegerField(bdu_u, UNIT_WEAPON_IF_ATTACK_DAMAGE_BASE, 0) == 18, \"field\")\n"
        "  call BlzSetUnitBaseDamage(bdu_u, 20, 1)\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(bdu_u, 1) == 20, \"a set base reads back as set\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set bdu_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BlzSetUnitWeaponIntegerField(bdu_u, UNIT_WEAPON_IF_ATTACK_DAMAGE_BASE, 0, 15)\n"
        "  call BlzSetUnitWeaponIntegerField(bdu_u, UNIT_WEAPON_IF_ATTACK_DAMAGE_NUMBER_OF_DICE, 0, 1)\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(bdu_u, 1) == 15, \"15 before the upgrade\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h', 'f', 'o', 'o'))
            archer = &globals.edicts[i];
    T_NOT_NULL(archer);
    if (archer) {
        G_ApplyPermanentAttackDamageBonus(archer, 3.0f); /* what researching Marksmanship's +3 does */
        T_EQ(archer->unit_state->attack1.damageBase, 18u);
        jass_callbyname(level.vm, "BDU_Upgraded", false);
        T_EQ(archer->unit_state->attack1.damageBase, 20u);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
