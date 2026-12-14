/*
 * t_blz_weapon_index.c -- the 1.29 Blz weapon natives count weapons from 1 (#1683). 1.29.2 measured with
 * tools/parity/probes/blz-weapon-index.j: a Footman's BlzGetUnitBaseDamage/DiceNumber/DiceSides/AttackCooldown at
 * index 0 read 0 / 0 / 0 / 0.000 and at index 1 its attack, 11 / 1 / 2 / 1.350; setting index 0 changed nothing,
 * setting index 1 changed the attack. Ours counted from 0. A map saved by a Reforged World Editor (w3i format 28 and
 * later) was written for Reforged, which counts from 0, and keeps that. The fixture's Footman has no weapon row, so
 * each script gives it the measured attack through the Reforged weapon fields, which count from 0 in both.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass_reforged(cstring_t src);

#define BWI_ARM \
    "  call BlzSetUnitWeaponIntegerField(u, UNIT_WEAPON_IF_ATTACK_DAMAGE_BASE, 0, 11)\n" \
    "  call BlzSetUnitWeaponIntegerField(u, UNIT_WEAPON_IF_ATTACK_DAMAGE_NUMBER_OF_DICE, 0, 1)\n" \
    "  call BlzSetUnitWeaponIntegerField(u, UNIT_WEAPON_IF_ATTACK_DAMAGE_SIDES_PER_DIE, 0, 2)\n" \
    "  call BlzSetUnitWeaponRealField(u, UNIT_WEAPON_RF_ATTACK_BASE_COOLDOWN, 0, 1.35)\n"

static edict_t *bwi_footman(void) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (ent->inuse && ent->class_id == MAKEFOURCC('h', 'f', 'o', 'o')) return ent;
    }
    return NULL;
}

TEST(wc3_blz_weapon_index, classic_maps_count_weapons_from_one) {
    mapInfo_t const *saved = level.mapinfo;
    static mapInfo_t classic = { .fileFormat = 25, .editorVersion = 6060 }; /* a 1.29 World Editor map */
    edict_t *footman;

    setup_test_world();
    level.mapinfo = &classic;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        BWI_ARM
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 1) == 11 and BlzGetUnitDiceNumber(u, 1) == 1, \"1 is the attack\")\n"
        "  call BJassAssert(BlzGetUnitDiceSides(u, 1) == 2 and BlzGetUnitAttackCooldown(u, 1) == 1.35, \"its dice\")\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 0) == 0, \"index 0 names no weapon\")\n"
        "  call BJassAssert(BlzGetUnitDiceNumber(u, 0) == 0 and BlzGetUnitDiceSides(u, 0) == 0, \"no dice at 0\")\n"
        "  call BJassAssert(BlzGetUnitAttackCooldown(u, 0) == 0.0, \"no cooldown at 0\")\n"
        "  call BlzSetUnitBaseDamage(u, 50, 0)\n"
        "  call BlzSetUnitAttackCooldown(u, 3.0, 0)\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 1) == 11, \"setting index 0 changes nothing\")\n"
        "  call BJassAssert(BlzGetUnitAttackCooldown(u, 1) == 1.35, \"nor the cooldown\")\n"
        "  call BlzSetUnitBaseDamage(u, 60, 1)\n"
        "  call BlzSetUnitDiceSides(u, 5, 1)\n"
        "  call BlzSetUnitAttackCooldown(u, 4.0, 1)\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 1) == 60, \"index 1 sets the attack\")\n"
        "  call BJassAssert(BlzGetUnitDiceSides(u, 1) == 5, \"its dice\")\n"
        "  call BJassAssert(BlzGetUnitAttackCooldown(u, 1) == 4.0, \"its cooldown\")\n"
        "endfunction\n"));
    footman = bwi_footman();
    T_NOT_NULL(footman);
    if (footman) T_FEQ(footman->unit_state->attack1.cooldown, 4.0f, 0.001f);
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.mapinfo = saved;
}

TEST(wc3_blz_weapon_index, reforged_maps_count_weapons_from_zero) {
    mapInfo_t const *saved = level.mapinfo;
    static mapInfo_t wide = { .fileFormat = 33 }; /* Footmen Frenzy Solo 1.7's war3map.w3i */

    setup_test_world();
    level.mapinfo = &wide;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        BWI_ARM
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 0) == 11 and BlzGetUnitAttackCooldown(u, 0) == 1.35, \"0 is it\")\n"
        "  call BlzSetUnitBaseDamage(u, 60, 0)\n"
        "  call BJassAssert(BlzGetUnitBaseDamage(u, 0) == 60, \"index 0 sets the attack\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.mapinfo = saved;
}

#endif
