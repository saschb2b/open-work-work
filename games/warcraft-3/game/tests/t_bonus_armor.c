#ifdef BZ_TESTS
#include "t_utils.h"

/* Fixed 40-point attacks against a Large Footman at armor 10 (#2263).
 * ANak is an Afak alias in AbilityData. A fabricated code of ANak hides its real attack modifier. */
static char const bonus_armor_rows[] =
    "ID;PWXL;N;EBB;Y3;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\n"
    "C;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"targs1\"\n"
    "C;Y2;X1;K\"AIpv\"\nC;Y2;X2;K\"AIpv\"\nC;Y2;X3;K1\nC;Y2;X4;K12\n"
    "C;Y2;X6;K20\nC;Y2;X7;K20\nC;Y2;X8;K\"BIpv\"\nC;Y2;X9;K\"air,ground,enemy,organic\"\n"
    "C;Y3;X1;K\"ANak\"\nC;Y3;X2;K\"Afak\"\nC;Y3;X3;K1\nC;Y3;X4;K15\nC;Y3;X5;K15\n"
    "C;Y3;X9;K\"air,ground,structure,enemy,neutral\"\nE\n";

TEST(wc3_bonus_armor, potion_and_inactive_orb_against_armor_ten) {
    bool const loaded = game.constants.combatConstantsLoaded;
    reset_entities();
    setup_test_world();
    game.constants.combatConstantsLoaded = false;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(bonus_armor_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0), *foot = alloc_test_unit(FS_SLKKey("hfoo"), 64, 0);
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->targtype = TARG_GROUND;
    hero->health.value = hero->health.max_value = 500;
    hero->unit_state->attack1.type = ATK_HERO;
    hero->unit_state->attack1.weapon = WPN_NORMAL;
    foot->s.player = 1;
    foot->svflags |= SVF_MONSTER;
    foot->targtype = TARG_GROUND;
    foot->unit_state->defense_type = 2; /* Large */
    foot->unit_state->armor_value = 10;
    foot->health.value = foot->health.max_value = 1000;
    S_ResolveAttackHit(hero, foot, 40);
    T_FEQ(foot->health.value, 975, 0.001f);
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AIpv"));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .entity = hero);
    T_ASSERT(S_AbilityMessage(hero, A_ITEM_USE, &call));
    T_FEQ(unit_status_modifier_total(hero, WC3_STATUS_MOD_ATTACK_DAMAGE_FLAT), 12, 0.001f);
    foot->health.value = 1000;
    S_ResolveAttackHit(hero, foot, 40);
    T_FEQ(foot->health.value, 967.5f, 0.001f);
    level.time += 21000;
    unit_updatestatuses(hero);
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("ANak"), .level = 1);
    foot->health.value = 1000;
    S_ResolveAttackHit(hero, foot, 40);
    T_FEQ(foot->health.value, 975, 0.001f);
    game.constants.combatConstantsLoaded = loaded;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A Destroyer given the Quill Spray variant in its ability list can switch it on and pay once at launch. */
TEST(wc3_bonus_armor, quill_spray_needs_autocast_and_mana) {
    UnitAbilities_t abilities = { .abilList = "ANak" };
    uint32_t const orb = FS_SLKKey("ANak");
    uint32_t code = 0, rank = 0;
    int bonus = 0;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(bonus_armor_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = alloc_test_unit(FS_SLKKey("ubsp"), 0, 0), *foot = alloc_test_unit(FS_SLKKey("hfoo"), 150, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->data.UnitAbilities = &abilities;
    unit->unit_state->attack1.weapon = WPN_MISSILE;
    unit->mana.value = unit->mana.max_value = 15;
    foot->s.player = 1;
    foot->svflags |= SVF_MONSTER;
    foot->targtype = TARG_GROUND;
    foot->health.value = foot->health.max_value = 500;
    T_ASSERT(!S_DestroyerOrbCommitAttack(unit, foot, &code, &rank, &bonus));
    abilities.defaultActiveAbility = orb;
    G_ApplyDefaultAutocast(unit);
    T_ASSERT(G_UnitAutocastIsOn(unit, orb));
    T_ASSERT(S_DestroyerOrbCommitAttack(unit, foot, &code, &rank, &bonus));
    T_EQ(code, orb);
    T_EQ(bonus, 15);
    T_FEQ(unit->mana.value, 0, 0.001f);
    T_ASSERT(!S_DestroyerOrbCommitAttack(unit, foot, &code, &rank, &bonus));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
