#ifdef BZ_TESTS
/* Footmen Frenzy & retail ability parity:
 * - AIpv (Vampiric Potion) and custom non-item aliases (e.g. A00L): timed bonus damage + life steal.
 * - ANbs (Orb of Darkness Black Arrow passive, via AIdf or direct): marks hit targets and raises UnitID1 on death.
 * - Avul (Invulnerable): carried item pickup/drop (with stacked items) and runtime UnitAddAbility/UnitRemoveAbility. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const aipv_anbs_avul_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"DataD1\"\nC;Y1;X10;K\"DataE1\"\n"
    "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"UnitID1\"\nC;Y1;X13;K\"levels\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X6;K6\nC;Y2;X7;K1\nC;Y2;X8;K1\nC;Y2;X9;K1\nC;Y2;X10;K1\nC;Y2;X13;K1\n"
    "C;Y3;X1;K\"AIpv\"\nC;Y3;X2;K\"AIpv\"\nC;Y3;X3;K\"air,ground,enemy,organic\"\nC;Y3;X4;K20\nC;Y3;X5;K20\n"
    "C;Y3;X6;K12\nC;Y3;X7;K0.75\nC;Y3;X11;K\"BIpv\"\nC;Y3;X13;K1\n"
    "C;Y4;X1;K\"A00L\"\nC;Y4;X2;K\"AIpv\"\nC;Y4;X3;K\"air,ground,enemy,organic\"\nC;Y4;X4;K10\nC;Y4;X5;K10\n"
    "C;Y4;X6;K15\nC;Y4;X7;K0.5\nC;Y4;X11;K\"BIpv\"\nC;Y4;X13;K1\n"
    "C;Y5;X1;K\"AIdf\"\nC;Y5;X2;K\"AIsb\"\nC;Y5;X3;K\"ground,air,ward\"\n"
    "C;Y5;X6;K6\nC;Y5;X7;K100\nC;Y5;X8;K100\nC;Y5;X9;K100\nC;Y5;X12;K\"ANbs\"\nC;Y5;X13;K1\n"
    "C;Y6;X1;K\"ANbs\"\nC;Y6;X2;K\"ANbs\"\nC;Y6;X3;K\"air,ground,enemy,organic,neutral\"\nC;Y6;X4;K3\n"
    "C;Y6;X7;K1\nC;Y6;X8;K80\nC;Y6;X11;K\"BNba,BNdm\"\nC;Y6;X12;K\"hfoo\"\nC;Y6;X13;K1\n"
    "C;Y7;X1;K\"Avul\"\nC;Y7;X2;K\"Avul\"\nC;Y7;X13;K1\nE\n";

static char const aipv_anbs_avul_items_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"droppable\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y2;X1;K\"odef\"\nC;Y2;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;Y2;X3;K\"AIdf\"\nC;Y2;X4;K1\nC;Y2;X5;K0\n"
    "C;Y3;X1;K\"I00H\"\nC;Y3;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;Y3;X3;K\"Avul\"\nC;Y3;X4;K1\nC;Y3;X5;K0\nE\n";

static edict_t *test_combat_unit(uint32_t id, uint32_t player, float x, float y, float hp) {
    static UnitData_t const raisable = { .deathType = 1 };
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = hp;
    u->unit_state->armor_value = 0.0f;
    u->data.UnitData = &raisable;
    u->die = unit_die;
    u->stand = unit_stand;
    return u;
}

static uint32_t count_player_summons(uint32_t player, uint32_t class_id) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t const *e = globals.edicts + i;
        if (e->inuse && e->s.player == player && e->class_id == class_id &&
            e->summon_ability && !M_IsDead(e))
            count++;
    }
    return count;
}

TEST(wc3_aipv_anbs_avul, vampiric_potion_and_custom_alias_grant_damage_and_lifesteal) {
    static UnitBalance_t const hero_bal = { .strength = 10, .agility = 10, .intelligence = 10, .maxHealth = 600.0f };
    slkTestData_t *ab_rows = parse_slk_string(aipv_anbs_avul_abilities_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    edict_t *hero, *enemy, *building;
    abilityitem_t item;
    abilityCall_t call;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    hero = test_combat_unit(MAKEFOURCC('H','p','a','l'), 0, 0, 0, 600.0f);
    hero->data.UnitBalance = &hero_bal;
    hero->health.value = 300.0f;
    enemy = test_combat_unit(MAKEFOURCC('h','f','o','o'), 1, 64, 0, 500.0f);
    building = test_combat_unit(MAKEFOURCC('h','t','o','w'), 1, 128, 0, 500.0f);
    building->s.flags |= EF_BUILDING; building->targtype = TARG_STRUCTURE;

    /* Stock AIpv via A_ITEM_USE: +12 flat damage and 75% lifesteal for 20s. */
    item = S_AbilityItem(MAKEFOURCC('A','I','p','v'));
    T_NOT_NULL(item.ability);
    call = MAKE(abilityCall_t, .item = &item, .entity = hero);
    T_ASSERT(item.ability && S_AbilityMessage(hero, A_ITEM_USE, &call));
    T_NOT_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','p','v')));
    T_FEQ(unit_status_modifier_total(hero, WC3_STATUS_MOD_ATTACK_DAMAGE_FLAT), 12.0f, 0.01f);

    S_ResolveAttackHit(hero, enemy, 20);
    T_FEQ(enemy->health.value, 500.0f - 32.0f, 0.01f);
    T_FEQ(hero->health.value, 300.0f + 24.0f, 0.01f);

    /* Structures are excluded by AIpv targs (air,ground,enemy,organic): no lifesteal. */
    hero->health.value = 300.0f;
    S_ResolveAttackHit(hero, building, 20);
    T_FEQ(hero->health.value, 300.0f, 0.01f);

    /* Expiry clears both flat damage and lifesteal. */
    level.time += 21000;
    unit_updatestatuses(hero);
    T_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','p','v')));
    T_FEQ(unit_status_modifier_total(hero, WC3_STATUS_MOD_ATTACK_DAMAGE_FLAT), 0.0f, 0.01f);
    enemy->health.value = 500.0f;
    hero->health.value = 300.0f;
    S_ResolveAttackHit(hero, enemy, 20);
    T_FEQ(enemy->health.value, 480.0f, 0.01f);
    T_FEQ(hero->health.value, 300.0f, 0.01f);

    /* Custom non-item alias A00L cast via A_EXECUTE: +15 damage, 50% lifesteal. */
    T_ASSERT(G_ActorAddSkill(hero, MAKEFOURCC('A','0','0','L')));
    item = S_AbilityItem(MAKEFOURCC('A','0','0','L'));
    call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(item.ability && S_AbilityMessage(hero, A_EXECUTE, &call));
    T_NOT_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','p','v')));
    enemy->health.value = 500.0f;
    hero->health.value = 300.0f;
    S_ResolveAttackHit(hero, enemy, 25);
    T_FEQ(enemy->health.value, 500.0f - 40.0f, 0.01f);
    T_FEQ(hero->health.value, 300.0f + 20.0f, 0.01f);

    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

TEST(wc3_aipv_anbs_avul, orb_of_darkness_anbs_raises_authored_minion_on_kill) {
    static UnitAbilities_t const hero_ab = { .abilList = "AInv" };
    static UnitBalance_t const hero_bal = { .strength = 10, .agility = 10, .intelligence = 10, .maxHealth = 600.0f };
    slkTestData_t *ab_rows = parse_slk_string(aipv_anbs_avul_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(aipv_anbs_avul_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    edict_t *hero, *victim1, *victim2, *victim3, *orb, *caster2;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    hero = test_combat_unit(MAKEFOURCC('H','p','a','l'), 0, 0, 0, 600.0f);
    hero->data.UnitAbilities = &hero_ab; hero->data.UnitBalance = &hero_bal;
    G_InitInventory(hero);
    orb = SP_SpawnAtLocation(MAKEFOURCC('o','d','e','f'), 0, &hero->s.origin2);
    T_NOT_NULL(orb);
    T_ASSERT(G_PickupItem(hero, orb));

    /* Killing blow with Orb of Darkness (AIdf -> ANbs UnitID=hfoo) raises authored minion immediately. */
    victim1 = test_combat_unit(MAKEFOURCC('h','p','e','a'), 1, 64, 0, 50.0f);
    T_EQ(count_player_summons(0, MAKEFOURCC('h','f','o','o')), 0);
    S_ResolveAttackHit(hero, victim1, 100);
    T_ASSERT(M_IsDead(victim1));
    T_EQ(count_player_summons(0, MAKEFOURCC('h','f','o','o')), 1);

    /* Non-lethal hit applies BNba mark; dying within Dur1=3s from another hit still raises minion. */
    victim2 = test_combat_unit(MAKEFOURCC('h','p','e','a'), 1, 128, 0, 200.0f);
    S_ResolveAttackHit(hero, victim2, 40);
    T_ASSERT(!M_IsDead(victim2));
    T_NOT_NULL(unit_findstatus(victim2, MAKEFOURCC('B','N','b','a')));
    level.time += 1000;
    T_Damage(victim2, hero, 300);
    T_ASSERT(M_IsDead(victim2));
    T_EQ(count_player_summons(0, MAKEFOURCC('h','f','o','o')), 2);

    /* Direct ANbs on a unit (without AIdf) also marks and raises on kill. */
    caster2 = test_combat_unit(MAKEFOURCC('h','f','o','o'), 0, 200, 0, 400.0f);
    T_ASSERT(G_ActorAddSkill(caster2, MAKEFOURCC('A','N','b','s')));
    victim3 = test_combat_unit(MAKEFOURCC('h','p','e','a'), 1, 264, 0, 50.0f);
    S_ResolveAttackHit(caster2, victim3, 100);
    T_ASSERT(M_IsDead(victim3));
    T_EQ(count_player_summons(0, MAKEFOURCC('h','f','o','o')), 3);

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

TEST(wc3_aipv_anbs_avul, carried_item_and_runtime_avul_toggle_invulnerability) {
    static UnitAbilities_t const hero_ab = { .abilList = "AInv" };
    static UnitBalance_t const hero_bal = { .strength = 10, .agility = 10, .intelligence = 10, .maxHealth = 600.0f };
    slkTestData_t *ab_rows = parse_slk_string(aipv_anbs_avul_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(aipv_anbs_avul_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    edict_t *hero, *enemy, *ring1, *ring2;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    hero = test_combat_unit(MAKEFOURCC('H','p','a','l'), 0, 0, 0, 600.0f);
    hero->data.UnitAbilities = &hero_ab; hero->data.UnitBalance = &hero_bal;
    G_InitInventory(hero);
    enemy = test_combat_unit(MAKEFOURCC('h','f','o','o'), 1, 64, 0, 400.0f);

    T_ASSERT(!S_UnitInvulnerable(hero));

    /* Picking up an item with Avul (e.g. Ring of J33Bus I00H) grants invulnerability. */
    ring1 = SP_SpawnAtLocation(MAKEFOURCC('I','0','0','H'), 0, &hero->s.origin2);
    ring2 = SP_SpawnAtLocation(MAKEFOURCC('I','0','0','H'), 0, &hero->s.origin2);
    T_ASSERT(G_PickupItem(hero, ring1));
    T_ASSERT(S_UnitInvulnerable(hero));
    T_Damage(hero, enemy, 50);
    T_FEQ(hero->health.value, 600.0f, 0.01f);

    /* Dropping one of two Avul items preserves invulnerability; dropping the last clears it. */
    T_ASSERT(G_PickupItem(hero, ring2));
    T_ASSERT(G_DropItemAt(hero, 0, &(vec2_t){ -64, 0 }));
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(G_DropItemAt(hero, 1, &(vec2_t){ -64, 0 }));
    T_ASSERT(!S_UnitInvulnerable(hero));
    T_Damage(hero, enemy, 50);
    T_FEQ(hero->health.value, 550.0f, 0.01f);

    /* Runtime UnitAddAbility/UnitRemoveAbility with Avul toggles invulnerability too. */
    T_ASSERT(G_ActorAddSkill(hero, MAKEFOURCC('A','v','u','l')));
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(G_ActorRemoveSkill(hero, MAKEFOURCC('A','v','u','l')));
    T_ASSERT(!S_UnitInvulnerable(hero));

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}
#endif
