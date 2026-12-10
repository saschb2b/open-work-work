#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const orbs_tp_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X5;K\"Cast1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"Area1\"\nC;X9;K\"Rng1\"\n"
    "C;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\nC;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\n"
    "C;X15;K\"BuffID1\"\nC;X16;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X4;K\"\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K6\nC;X11;K1\nC;X12;K1\nC;X13;K1\nC;X14;K1\nC;X15;K\"\"\nC;X16;K\"\"\n"
    "C;X1;Y3;K\"AIcb\"\nC;X2;K\"AIcb\"\nC;X3;K1\nC;X4;K\"ground,air,ward\"\nC;X5;K0\nC;X6;K5\nC;X7;K5\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K5\nC;X11;K5\nC;X12;K0\nC;X13;K0\nC;X14;K2\nC;X15;K\"BIcb\"\nC;X16;K\"\"\n"
    "C;X1;Y4;K\"AIfb\"\nC;X2;K\"AIfb\"\nC;X3;K1\nC;X4;K\"ground,air,ward\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K140\nC;X9;K0\n"
    "C;X10;K5\nC;X11;K0\nC;X12;K0\nC;X13;K0\nC;X14;K2\nC;X15;K\"\"\nC;X16;K\"\"\n"
    "C;X1;Y5;K\"AIll\"\nC;X2;K\"AIsb\"\nC;X3;K1\nC;X4;K\"ground,air,ward\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K5\nC;X11;K100\nC;X12;K0\nC;X13;K100\nC;X14;K2\nC;X15;K\"\"\nC;X16;K\"AIpg\"\n"
    "C;X1;Y6;K\"AIpg\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"air,ground,friend,enemy\"\nC;X5;K0\nC;X6;K15\nC;X7;K5\nC;X8;K0\nC;X9;K700\n"
    "C;X10;K5\nC;X11;K0\nC;X12;K400\nC;X13;K3\nC;X14;K1\nC;X15;K\"Bprg\"\nC;X16;K\"\"\n"
    "C;X1;Y7;K\"AItp\"\nC;X2;K\"AItp\"\nC;X3;K1\nC;X4;K\"structure,vuln,invu\"\nC;X5;K5\nC;X6;K0\nC;X7;K0\nC;X8;K1100\nC;X9;K99999\n"
    "C;X10;K90\nC;X11;K1\nC;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K\"\"\nC;X16;K\"\"\n"
    "E\n";

static char const orbs_tp_items_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"droppable\"\nC;X5;K\"usable\"\n"
    "C;X1;Y2;K\"ocor\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AIcb\"\nC;X4;K1\nC;X5;K0\n"
    "C;X1;Y3;K\"ofir\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AIfb\"\nC;X4;K1\nC;X5;K0\n"
    "C;X1;Y4;K\"oli2\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AIll\"\nC;X4;K1\nC;X5;K0\n"
    "E\n";

static edict_t *orb_test_unit(uint32_t id, uint32_t player, float x, float y) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 500.0f;
    u->unit_state->attack1.type = ATK_HERO;
    u->unit_state->attack1.weapon = WPN_NORMAL;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    u->stand = unit_stand;
    return u;
}

TEST(wc3_items_orbs_tp_retail, corruption_armor_fire_splash_air_attack_and_hero_proc_chance) {
    slkTestData_t *ab_rows = parse_slk_string(orbs_tp_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(orbs_tp_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    static UnitAbilities_t const hero_ab = { .abilList = "AInv" };
    static UnitBalance_t const hero_bal = { .strength = 10 };
    edict_t *hero, *enemy, *nearby, *flyer, *enemy_hero, *item;
    float base_armor;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    hero = orb_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0, 0);
    hero->data.UnitAbilities = &hero_ab; hero->data.UnitBalance = &hero_bal;
    G_InitInventory(hero);
    enemy = orb_test_unit(MAKEFOURCC('h','f','o','o'), 1, 64, 0);
    nearby = orb_test_unit(MAKEFOURCC('h','f','o','o'), 1, 120, 0);
    flyer = orb_test_unit(MAKEFOURCC('h','g','r','y'), 1, 200, 0);
    flyer->targtype = TARG_AIR; flyer->aiflags |= AI_FLYING;
    enemy_hero = orb_test_unit(MAKEFOURCC('O','b','l','a'), 1, 64, 64);
    enemy_hero->data.UnitBalance = &hero_bal;

    /* Without an orb, melee hero cannot attack air. */
    T_ASSERT(!S_AttackCanTarget(hero, flyer));

    /* Equip Orb of Corruption (ocor -> AIcb: DataB=5 armor penalty, DataE=2 air attack). */
    item = SP_SpawnAtLocation(MAKEFOURCC('o','c','o','r'), 0, &hero->s.origin2);
    T_ASSERT(G_PickupItem(hero, item));
    T_ASSERT(S_AttackCanTarget(hero, flyer));
    base_armor = G_UnitArmorValue(enemy);
    S_ResolveAttackHit(hero, enemy, 50);
    T_ASSERT(S_UnitHasStatus(enemy, MAKEFOURCC('B','I','c','b')));
    T_FEQ(G_UnitArmorValue(enemy), base_armor - 5.0f, 0.01f);
    T_ASSERT(G_DropItemAt(hero, 0, &(vec2_t){ -100, 0 }));
    T_ASSERT(!S_AttackCanTarget(hero, flyer));

    /* Equip Orb of Fire (ofir -> AIfb: Area=140, DataA=5 fire splash, DataE=2 air attack). */
    item = SP_SpawnAtLocation(MAKEFOURCC('o','f','i','r'), 0, &hero->s.origin2);
    T_ASSERT(G_PickupItem(hero, item));
    T_ASSERT(S_AttackCanTarget(hero, flyer));
    nearby->health.value = 500.0f;
    S_ResolveAttackHit(hero, enemy, 100);
    /* Nearby enemy takes only AIfb DataA1=5 splash, NOT full 100 attack damage. */
    T_FEQ(nearby->health.value, 495.0f, 0.01f);
    T_ASSERT(G_DropItemAt(hero, 0, &(vec2_t){ -100, 0 }));

    /* Equip Orb of Lightning (oli2 -> AIll: DataB=100 units, DataC=0 heroes). */
    item = SP_SpawnAtLocation(MAKEFOURCC('o','l','i','2'), 0, &hero->s.origin2);
    T_ASSERT(G_PickupItem(hero, item));
    S_ResolveAttackHit(hero, enemy_hero, 20);
    T_ASSERT(!S_UnitHasStatus(enemy_hero, MAKEFOURCC('B','p','r','g')));
    S_ResolveAttackHit(hero, enemy, 20);
    T_ASSERT(S_UnitHasStatus(enemy, MAKEFOURCC('B','p','r','g')));

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

TEST(wc3_items_orbs_tp_retail, town_portal_channels_cast1_five_seconds_and_grants_invulnerability) {
    static char const unit_data_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"buffType\"\n"
        "C;Y2;X1;K\"htow\"\nC;Y2;X2;K\"townhall\"\nE\n";
    slkTestData_t *ab_rows = parse_slk_string(orbs_tp_abilities_slk);
    slkTestData_t *ud_rows = parse_slk_string(unit_data_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_ud = G_SetSLKRows("UnitData", ud_rows);
    static UnitAbilities_t const hero_ab = { .abilList = "AItp" };
    edict_t *hero, *hall;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    hero = orb_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0, 0);
    hero->data.UnitAbilities = &hero_ab;
    hall = orb_test_unit(MAKEFOURCC('h','t','o','w'), 0, 400, 0);
    hall->s.flags |= EF_BUILDING; hall->targtype = TARG_STRUCTURE;

    T_ASSERT(S_CastUnitTargetSpell(hero, MAKEFOURCC('A','I','t','p'), hall));
    /* Hero is invulnerable while channeling AItp. */
    T_ASSERT(S_UnitInvulnerable(hero));

    /* After 2s (< Cast1=5s), hero has NOT teleported yet (previously teleported at DataB1=1s). */
    level.time = 3000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) > 250.0f);
    T_ASSERT(S_UnitInvulnerable(hero));

    /* At 5s (level.time = 6000), hero arrives at Town Hall and loses TP invulnerability. */
    level.time = 6000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) < 150.0f);
    T_ASSERT(!S_UnitInvulnerable(hero));

    G_SetSLKRows("UnitData", old_ud); free_slk_rows(ud_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}
#endif
