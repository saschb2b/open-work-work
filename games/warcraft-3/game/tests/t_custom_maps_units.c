#ifdef BZ_TESTS
/* Regression tests for the unit data custom maps rely on (docs/games/warcraft-3/custom-map-compatibility.md): unit
 * type and classification checks, construction progress, the attacks a map's object data gives or takes, and the
 * events a building raises when it finishes training. Each test recreates the map's construct in a small script; no
 * test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>
#include <time.h>

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* Element TD, Burbenog TD, Castle Fight and DDay ask IsUnitIdType whether a unit type flies, is mechanical, undead, a
 * worker or a structure. The native was missing, and the "unimplemented native" error ended the calling trigger.
 * The map's own custom units carry the answer in their object data, so the test authors them as a map does. */
TEST(wc3_custom_maps, is_unit_id_type_reads_the_unit_type_data) {
    uint32_t const base_id = MAKEFOURCC('h','f','o','o');
    int32_t building = 1;
    unitModification_t flyer_mods[] = {
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "Mechanical,Undead" },
        { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_string, .data = "fly" },
    };
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "Peon" },
        { .modID = MAKEFOURCC('u','b','d','g'), .type = mod_int, .data = &building },
    };
    unitData_t custom[] = {
        { .originalUnitID = base_id, .newUnitID = MAKEFOURCC('h','0','0','1'), .numbeOfModifications = 2, .modifications = flyer_mods },
        { .originalUnitID = base_id, .newUnitID = MAKEFOURCC('h','0','0','2'), .numbeOfModifications = 2, .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','3') },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 3, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    bool ok;

    setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_FLYING), \"h001 flies\")\n"
        "    call BJassAssert(not IsUnitIdType('h001', UNIT_TYPE_GROUND), \"a flyer is not ground\")\n"
        "    call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_MECHANICAL), \"h001 is mechanical\")\n"
        "    call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_UNDEAD), \"h001 is undead\")\n"
        "    call BJassAssert(not IsUnitIdType('h001', UNIT_TYPE_PEON), \"h001 is no worker\")\n"
        "    call BJassAssert(not IsUnitIdType('h001', UNIT_TYPE_STRUCTURE), \"h001 is no structure\")\n"
        "    call BJassAssert(IsUnitIdType('h002', UNIT_TYPE_PEON), \"h002 is a worker\")\n"
        "    call BJassAssert(IsUnitIdType('h002', UNIT_TYPE_STRUCTURE), \"h002 is a structure\")\n"
        "    call BJassAssert(IsUnitIdType('h002', UNIT_TYPE_GROUND), \"h002 stands on the ground\")\n"
        "    call BJassAssert(not IsUnitIdType('h002', UNIT_TYPE_MECHANICAL), \"h002 is not mechanical\")\n"
        "    call BJassAssert(IsUnitIdType('H003', UNIT_TYPE_HERO) and IsHeroUnitId('H003'), \"H003 is a hero\")\n"
        "    call BJassAssert(not IsUnitIdType('h001', UNIT_TYPE_HERO) and not IsHeroUnitId('h001'), \"h001 is no hero\")\n"
        "    call BJassAssert(not IsUnitIdType('h001', null), \"a null type is false\")\n"
        "endfunction\n");
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    T_ASSERT(ok);
}

/* Legion TD Mega places its fighters' buildings half built with UnitSetConstructionProgress; the native was missing. */
TEST(wc3_custom_maps, construction_progress_follows_the_script) {
    UnitBalance_t balance;
    edict_t *building;
    construction_t *site;

    setup_test_world();
    building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    balance = *building->data.UnitBalance;
    balance.buildTime = 60;
    building->data.UnitBalance = &balance;
    building->build = building;
    building->svflags |= SVF_MONSTER;
    G_AddConstruction(building);
    gi.LinkEntity(building);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local group g = CreateGroup()\n"
        "    call GroupEnumUnitsInRange(g, 0, 0, 64, null)\n"
        "    call BJassAssert(FirstOfGroup(g) != null, \"the building is found\")\n"
        "    call UnitSetConstructionProgress(FirstOfGroup(g), 25)\n"
        "    call UnitSetConstructionProgress(null, 50)\n"
        "endfunction\n"));
    T_ASSERT((site = G_GetConstruction(building)) != NULL);
    T_FEQ(site->progress, 15000.0f, 0.5f); /* a quarter of 60 s */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local group g = CreateGroup()\n"
        "    call GroupEnumUnitsInRange(g, 0, 0, 64, null)\n"
        "    call UnitSetConstructionProgress(FirstOfGroup(g), 100)\n"
        "endfunction\n"));
    T_ASSERT(G_GetConstruction(building) == NULL);
}

/* Footmen Frenzy marks its barracks `townhall` in the map's unit data and sends every new footman to the rally point
 * of a town hall of its owner; Castle Fight, DotA and Legion TD filter units by sapper, ancient and giant. IsUnitType
 * answered a live unit's state (hero, dead, flying...) but false for every classification word, so the footmen never
 * moved. UnitRemoveType takes a word away from one unit and UnitAddType gives it back. */
TEST(wc3_custom_maps, is_unit_type_reads_the_unit_classification) {
    uint32_t const base_id = MAKEFOURCC('h','f','o','o');
    int32_t building = 1;
    unitModification_t hall_mods[] = {
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "mechanical,townhall" },
        { .modID = MAKEFOURCC('u','b','d','g'), .type = mod_int, .data = &building },
        { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &building }, /* gives the hall a rally */
    };
    unitModification_t giant_mods[] = {
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "Giant,Sapper" },
    };
    unitData_t custom[] = {
        { .originalUnitID = base_id, .newUnitID = MAKEFOURCC('h','0','0','1'), .numbeOfModifications = 3, .modifications = hall_mods },
        { .originalUnitID = base_id, .newUnitID = MAKEFOURCC('h','0','0','2'), .numbeOfModifications = 1, .modifications = giant_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    bool ok;

    setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "globals\n"
        "    unit spawned = null\n"
        "endglobals\n"
        "function IsHall takes nothing returns boolean\n"
        "    return IsUnitType(GetFilterUnit(), UNIT_TYPE_TOWNHALL)\n"
        "endfunction\n"
        "function SendToRally takes nothing returns nothing\n"
        "    if GetUnitRallyUnit(GetEnumUnit()) != GetEnumUnit() then\n"
        "        call IssuePointOrderLoc(spawned, \"attack\", GetUnitRallyPoint(GetEnumUnit()))\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local unit hall = CreateUnit(Player(0), 'h001', 0.0, 0.0, 0.0)\n"
        "    local unit giant = CreateUnit(Player(0), 'h002', 600.0, 0.0, 0.0)\n"
        "    local group halls = CreateGroup()\n"
        "    call BJassAssert(IsUnitType(hall, UNIT_TYPE_TOWNHALL), \"the hall is a town hall\")\n"
        "    call BJassAssert(IsUnitType(hall, UNIT_TYPE_MECHANICAL), \"the hall is mechanical\")\n"
        "    call BJassAssert(not IsUnitType(hall, UNIT_TYPE_GIANT), \"the hall is no giant\")\n"
        "    call BJassAssert(IsUnitType(giant, UNIT_TYPE_GIANT), \"h002 is a giant\")\n"
        "    call BJassAssert(IsUnitType(giant, UNIT_TYPE_SAPPER), \"h002 is a sapper\")\n"
        "    call BJassAssert(not IsUnitType(giant, UNIT_TYPE_TOWNHALL), \"h002 is no town hall\")\n"
        "    call BJassAssert(not IsUnitType(giant, UNIT_TYPE_ANCIENT), \"h002 is no ancient\")\n"
        "    call UnitRemoveType(giant, UNIT_TYPE_SAPPER)\n"
        "    call BJassAssert(not IsUnitType(giant, UNIT_TYPE_SAPPER), \"a removed word is gone\")\n"
        "    call BJassAssert(IsUnitType(giant, UNIT_TYPE_GIANT), \"the other words stay\")\n"
        "    call UnitAddType(giant, UNIT_TYPE_SAPPER)\n"
        "    call UnitAddType(giant, UNIT_TYPE_ANCIENT)\n"
        "    call BJassAssert(IsUnitType(giant, UNIT_TYPE_SAPPER), \"an added word is back\")\n"
        "    call BJassAssert(IsUnitType(giant, UNIT_TYPE_ANCIENT), \"a new word is added\")\n"
        "    call GroupEnumUnitsOfPlayer(halls, Player(0), Condition(function IsHall))\n"
        "    call BJassAssert(FirstOfGroup(halls) == hall, \"the hall is found\")\n"
        "    call GroupRemoveUnit(halls, hall)\n"
        "    call BJassAssert(FirstOfGroup(halls) == null, \"nothing else is a town hall\")\n"
        "    call GroupAddUnit(halls, hall)\n"
        "    call IssuePointOrder(hall, \"setrally\", 1500.0, 0.0)\n"
        "    set spawned = CreateUnit(Player(0), 'hfoo', 0.0, 300.0, 0.0)\n"
        "    call ForGroup(halls, function SendToRally)\n"
        "    call BJassAssert(GetUnitCurrentOrder(spawned) == OrderId(\"attack\"), \"the footman attacks the rally\")\n"
        "endfunction\n");
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    T_ASSERT(ok);
}

/* A word UnitRemoveType took away stays away after a load (save version 166). */
TEST(wc3_save, removed_unit_classification_round_trips) {
    PATHSTR filename;
    edict_t *unit;
    UnitBalance_t balance;
    uint32_t number;

    strlcpy(filename, Test_TempPath("wc3-unit-classification-save.bin"), sizeof(filename));
    setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    balance = *unit->data.UnitBalance;
    balance.type = "Peon,Sapper";
    unit->data.UnitBalance = &balance;
    unit->script_unit_types = 1u << 19; /* UNIT_TYPE_ANCIENT added */
    unit->script_unit_types_removed = 1u << 17; /* UNIT_TYPE_SAPPER removed */
    number = unit->s.number;
    T_ASSERT(WriteGame(filename));
    unit->script_unit_types = unit->script_unit_types_removed = 0;
    T_ASSERT(ReadGame(filename));
    unit = globals.edicts + number;
    T_EQ(unit->script_unit_types, 1u << 19);
    T_EQ(unit->script_unit_types_removed, 1u << 17);
}

/* Line Tower Wars 7 builds its towers from the Farm (weapsOn 0) and gives them an attack in object data; its creeps
 * are Footmen with uaen 0. The weapons table took no map edits: the towers never fired and the creeps hit the maze.
 * The Farm here has no attack and the Footman one, so the test passes only when the map's edits apply. */
static void weapon_override_units(edict_t **tower, edict_t **creep, edict_t **enemy) {
    *tower = *creep = *enemy = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','3')) *tower = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','4')) *creep = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) *enemy = ent;
}

TEST(wc3_custom_maps, map_weapon_edits_give_and_take_attacks) {
    static char const weapons[] =
        "ID;PWXL;N;EBB;Y3;X10\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
        "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
        "C;Y1;X10;K\"dice1\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
        "C;Y3;X5;K\"normal\"\nC;Y3;X6;K11\nC;Y3;X7;K90\nC;Y3;X8;K1.35\nC;Y3;X9;K500\nC;Y3;X10;K1\nE\n";
    static char const data[] =
        "ID;PWXL;N;EBB;Y3;X3\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";
    int32_t const on = 1, off = 0, damage = 23, dice = 1, range = 600;
    float const cooldown = 0.9f, acquire = 700.0f;
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&on },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_string, .data = "ground,air" },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "pierce" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_string, .data = "instant" },
        { .modID = MAKEFOURCC('u','a','1','b'), .type = mod_int, .data = (void *)&damage },
        { .modID = MAKEFOURCC('u','a','1','d'), .type = mod_int, .data = (void *)&dice },
        { .modID = MAKEFOURCC('u','a','1','r'), .type = mod_int, .data = (void *)&range },
        { .modID = MAKEFOURCC('u','a','1','c'), .type = mod_real, .data = (void *)&cooldown },
        { .modID = MAKEFOURCC('u','a','c','q'), .type = mod_real, .data = (void *)&acquire },
    };
    unitModification_t creep_mods[] = { { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&off } };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = sizeof(tower_mods) / sizeof(*tower_mods), .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','4'), .numbeOfModifications = 1, .modifications = creep_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    slkTestData_t *rows = parse_slk_string(weapons), *data_rows = parse_slk_string(data), *old_rows, *old_data;
    cstring_t filename = Test_TempPath("wc3-map-weapons-save-test.bin");
    edict_t *tower, *creep, *enemy;
    bool ok;

    reset_entities(); setup_test_world();
    old_rows = G_SetSLKRows("UnitWeapons", rows);
    old_data = G_SetSLKRows("UnitData", data_rows);
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateUnit(Player(0), 'h003', 0.0, 0.0, 270.0)\n"
        "    call CreateUnit(Player(0), 'h004', 0.0, 400.0, 270.0)\n"
        "    call CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 270.0)\n"
        "endfunction\n");
    weapon_override_units(&tower, &creep, &enemy);
    T_ASSERT(ok);
    T_ASSERT(tower && creep && enemy);
    if (tower && creep && enemy) {
        T_EQ(tower->data.UnitWeapons->attacksEnabled, 1);
        T_EQ(tower->unit_state->attack1.targetsAllowed, WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR);
        T_EQ(tower->unit_state->attack1.type, ATK_PIERCE);
        T_EQ(tower->unit_state->attack1.damageBase, 23);
        T_FEQ(tower->unit_state->attack1.range, 600.0f, 0.001f);
        T_FEQ(tower->unit_state->attack1.cooldown, 0.9f, 0.001f);
        T_ASSERT(S_AttackCanTarget(tower, enemy));
        T_ASSERT(G_FindNearestEnemy(tower, 700.0f) == enemy);
        T_EQ(creep->data.UnitWeapons->attacksEnabled, 0);
        T_ASSERT(!S_AttackCanTarget(creep, enemy));
        T_ASSERT(!S_UnitAttackSlotEnabled(creep, 0));
        T_ASSERT(S_AttackCanTarget(enemy, creep));
        /* The edits live in the map, not the save: loading binds the units to the same rows again. */
        T_ASSERT(WriteGame(filename));
        T_ASSERT(ReadGame(filename));
        weapon_override_units(&tower, &creep, &enemy);
        T_ASSERT(tower && creep && enemy);
        if (tower && creep && enemy) {
            T_EQ(tower->unit_state->attack1.damageBase, 23);
            T_ASSERT(S_AttackCanTarget(tower, enemy));
            T_ASSERT(!S_AttackCanTarget(creep, enemy));
        }
        remove(filename);
    }
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    G_SetSLKRows("UnitWeapons", old_rows);
    G_SetSLKRows("UnitData", old_data);
    free_slk_rows(data_rows);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

/* Legend of the Dragon raises MaxHeroLevel past 2900 in its gameplay constants and sets heroes to level 2900 at init.
 * The hero XP table summed NeedHeroXP by replaying the list and its formula for every level and every lookup, cubic
 * in the level: that call ran for minutes. Fixture: NeedHeroXP=100,250 then f(i) = f(i-1) + 7. */
TEST(wc3_custom_maps, hero_raised_to_level_2900_gets_the_formula_xp_at_once) {
    stbIniCache_t custom = { 0 };
    void *old_misc = game.config.misc.source;
    uint32_t want = 100 + 250, need = 250;
    clock_t start;
    reset_entities();
    setup_test_world();
    G_FreeEventQueue();
    T_ASSERT(Stb_IniCacheLoad(&custom, "TestData\\HeroXPHighLevel.txt"));
    game.config.misc.source = custom.source;
    for (uint32_t i = 2; i < 2899; i++) want += need += 7;
    start = clock();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    unit hero = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "    call SetHeroLevel(hero, 2900, false)\n"
        "    call BJassAssert(GetHeroLevel(hero) == 2900, \"the hero reached level 2900\")\n"
        "endfunction\n"));
    T_ASSERT(clock() - start < 2 * CLOCKS_PER_SEC);
    T_EQ(level.events.write - level.events.read, 2899 * 2);
    for (uint32_t i = 1; i < globals.num_edicts; i++)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && G_UnitIsHero(&g_edicts[i]))
            T_EQ((int)g_edicts[i].unit_state->hero.xp, (int)want);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    G_FreeEventQueue();
    game.config.misc.source = old_misc;
    Stb_IniCacheFree(&custom);
}

/* Legend of the Dragon's NeedHeroXP (120, then f(i) = f(i-1) + 100*i) passes UINT32_MAX near level 630, and its
 * MaxHeroLevel is 9000. From there every level needs the same saturated XP, so the level read back from the XP was
 * 9000: SetHeroLevel(u, 2000) made 18,000 level events and met the map's "level 4000" victory condition at init.
 * SetHeroLevel sets the level it is given, also once the XP has nowhere left to grow. */
TEST(wc3_custom_maps, set_hero_level_past_the_xp_range_sets_that_level) {
    stbIniCache_t custom = { 0 };
    void *old_misc = game.config.misc.source;
    reset_entities();
    setup_test_world();
    G_FreeEventQueue();
    T_ASSERT(Stb_IniCacheLoad(&custom, "TestData\\HeroXPSaturating.txt"));
    game.config.misc.source = custom.source;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    unit hero = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "    call SetHeroLevel(hero, 2000, false)\n"
        "    call BJassAssert(GetHeroLevel(hero) == 2000, \"SetHeroLevel 2000 gives level 2000\")\n"
        "    call SetHeroLevel(hero, 2100, false)\n"
        "    call BJassAssert(GetHeroLevel(hero) == 2100, \"a saturated XP still takes the next SetHeroLevel\")\n"
        "endfunction\n"));
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    T_EQ(level.events.write - level.events.read, 2099 * 2);
    G_FreeEventQueue();
    game.config.misc.source = old_misc;
    Stb_IniCacheFree(&custom);
}
/* Line Tower War 25.1 sells a tower by training its Sell unit (h01C) in it. On EVENT_PLAYER_UNIT_TRAIN_FINISH the map
 * removes GetTriggerUnit(), the tower, and GetTrainedUnit(), then pays the removed tower's point value. The event
 * named the trained unit as its triggering unit, so the map removed the Sell unit twice, paid its point value and
 * left the tower standing; the trainer's own EVENT_UNIT_TRAIN_FINISH never fired. A second tower, which the map's
 * trigger here leaves alone, carries the unit event, so the check does not depend on which event runs first. */
TEST(wc3_custom_maps, train_finish_names_the_trainer) {
    int32_t const zero = 0, one = 1, tower_points = 30, sell_points = 100;
    float const tower_life = 250.0f;
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "h01C" },
        { .modID = MAKEFOURCC('u','p','o','i'), .type = mod_int, .data = (void *)&tower_points },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&tower_life },
    };
    unitModification_t sell_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = (void *)&one },
        { .modID = MAKEFOURCC('u','p','o','i'), .type = mod_int, .data = (void *)&sell_points },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 3, .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','1','C'), .numbeOfModifications = 5, .modifications = sell_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    uint32_t towers = 0, sells = 0;
    bool ok;

    reset_entities(); setup_test_world();
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "globals\n"
        "    integer trainer = 0\n"
        "    integer trained = 0\n"
        "    integer refund = 0\n"
        "    integer gold = 0\n"
        "    integer own = 0\n"
        "    unit keep = null\n"
        "endglobals\n"
        "function Sell takes nothing returns nothing\n"
        "    if GetTrainedUnitType() == 'h01C' and GetTriggerUnit() != keep then\n"
        "        set trainer = GetUnitTypeId(GetTriggerUnit())\n"
        "        set trained = GetUnitTypeId(GetTrainedUnit())\n"
        "        call RemoveUnit(GetTriggerUnit())\n"
        "        call RemoveUnit(GetTrainedUnit())\n"
        "        set refund = GetUnitPointValue(GetTriggerUnit())\n"
        "        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, gold + refund)\n"
        "    endif\n"
        "endfunction\n"
        "function OwnFinish takes nothing returns nothing\n"
        "    if GetTriggerUnit() == keep and GetTrainedUnitType() == 'h01C' then\n"
        "        set own = own + 1\n"
        "    endif\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(trainer == 'h003', \"GetTriggerUnit is the tower that trained\")\n"
        "    call BJassAssert(trained == 'h01C', \"GetTrainedUnit is the Sell unit\")\n"
        "    call BJassAssert(refund == 30, \"the refund is the removed tower's point value\")\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == gold + 30, \"paid 30\")\n"
        "    call BJassAssert(own == 1, \"the tower's own train-finish event fired once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local unit tower = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)\n"
        "    call TriggerAddAction(t, function Sell)\n"
        "    set t = CreateTrigger()\n"
        "    set keep = CreateUnit(Player(0), 'h003', -256.0, 192.0, 270.0)\n"
        "    set gold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
        "    call TriggerRegisterUnitEvent(t, keep, EVENT_UNIT_TRAIN_FINISH)\n"
        "    call TriggerAddAction(t, function OwnFinish)\n"
        "    call BJassAssert(IssueImmediateOrderById(tower, 'h01C'), \"the tower trains its Sell unit\")\n"
        "    call BJassAssert(IssueImmediateOrderById(keep, 'h01C'), \"the kept tower trains one too\")\n"
        "endfunction\n");
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 40) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == MAKEFOURCC('h','0','0','3')) towers++;
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == MAKEFOURCC('h','0','1','C')) sells++;
    T_ASSERT(ok);
    T_EQ(towers, 1);
    T_EQ(sells, 1);
    T_ASSERT(check_jass("Check"));
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

/* BattleShips' captain ships are Paladin copies with Hit Points 200 and the map's Misc giving nothing per Strength.
 * World Editor's uhpm, umpm and udef edit UnitBalance HP, manaN and def (UnitMetaData.slk); realHP, realM and realdef
 * are its previews. The edit went to the previews, which heroes do not read and units read in place of HP and def:
 * the ships had the Paladin's 100 life and a custom unit kept its stock armor. Stock-shaped rows: both column sets. */
TEST(wc3_custom_maps, edited_hit_points_mana_and_armor_reach_heroes_and_units) {
    static cstring_t const balance_slk =
        "ID;PWXL;N;EBB;Y3;X13\n"
        "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"HP\"\nC;Y1;X3;K\"realHP\"\nC;Y1;X4;K\"manaN\"\nC;Y1;X5;K\"realM\"\n"
        "C;Y1;X6;K\"def\"\nC;Y1;X7;K\"realdef\"\nC;Y1;X8;K\"STR\"\nC;Y1;X9;K\"INT\"\nC;Y1;X10;K\"AGI\"\n"
        "C;Y1;X11;K\"Primary\"\nC;Y1;X12;K\"spd\"\nC;Y1;X13;K\"regenType\"\n"
        "C;Y2;X1;K\"Hpal\"\nC;Y2;X2;K100\nC;Y2;X3;K650\nC;Y2;X4;K0\nC;Y2;X5;K255\nC;Y2;X6;K2\nC;Y2;X7;K3.9\n"
        "C;Y2;X8;K22\nC;Y2;X9;K17\nC;Y2;X10;K13\nC;Y2;X11;K\"STR\"\nC;Y2;X12;K270\nC;Y2;X13;K\"none\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K420\nC;Y3;X3;K420\nC;Y3;X4;K\" - \"\nC;Y3;X5;K\" - \"\nC;Y3;X6;K2\nC;Y3;X7;K2\n"
        "C;Y3;X8;K\" - \"\nC;Y3;X9;K\" - \"\nC;Y3;X10;K\" - \"\nC;Y3;X12;K270\nC;Y3;X13;K\"none\"\nE\n";
    int32_t ship_hp = 200, ship_mana = 40, ship_def = 5, unit_hp = 333, unit_def = 7;
    unitModification_t ship_mods[] = {
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &ship_hp },
        { .modID = MAKEFOURCC('u','m','p','m'), .type = mod_int, .data = &ship_mana },
        { .modID = MAKEFOURCC('u','d','e','f'), .type = mod_int, .data = &ship_def },
    };
    unitModification_t unit_mods[] = {
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &unit_hp },
        { .modID = MAKEFOURCC('u','d','e','f'), .type = mod_int, .data = &unit_def },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','0'),
          .numbeOfModifications = 3, .modifications = ship_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','0'),
          .numbeOfModifications = 2, .modifications = unit_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved_mapinfo = level.mapinfo;
    slkTestData_t *rows = parse_slk_string(balance_slk), *old = G_SetSLKRows("UnitBalance", rows);
    typeof(game.constants) const saved_constants = game.constants;
    edict_t *ship = NULL, *unit = NULL;

    reset_entities();
    setup_test_world();
    /* BattleShips' war3mapMisc.txt: nothing per attribute point, so a hero's life is exactly its Hit Points. */
    game.constants.combatConstantsLoaded = true;
    game.constants.strHitPointBonus = game.constants.intManaBonus = 0.0f;
    game.constants.agiDefenseBonus = game.constants.agiDefenseBase = 0.0f;
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'H000', 0.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'h000', 256.0, 0.0, 0.0)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (!ent->inuse || !ent->unit_state) continue;
        if (ent->class_id == MAKEFOURCC('H','0','0','0')) ship = ent;
        if (ent->class_id == MAKEFOURCC('h','0','0','0')) unit = ent;
    }
    T_NOT_NULL(ship);
    T_NOT_NULL(unit);
    if (ship && unit) {
        T_FEQ(ship->health.max_value, 200.0f, 0.001f);
        T_FEQ(ship->health.value, 200.0f, 0.001f);
        T_FEQ(ship->mana.max_value, 40.0f, 0.001f);
        T_FEQ(ship->unit_state->armor_value, 5.0f, 0.001f);
        T_FEQ(unit->health.max_value, 333.0f, 0.001f);
        T_FEQ(unit->unit_state->armor_value, 7.0f, 0.001f);
    }
    reset_entities();
    game.constants = saved_constants;
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_mapinfo;
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
    setup_test_world();
}
#endif
