#ifdef BZ_TESTS
/*
 * t_unit_names.c — natives that name a unit type by its UnitUI.slk "name".
 *
 * Retail (Warcraft III.exe 1.29.2) has one name table behind UnitId, UnitId2String and every native that takes a
 * unit name: the stock row's name ("footman"), "custom_" + rawcode for a map's object-editor unit, looked up
 * without case. A rawcode string names nothing, and an id without a name gives null. The engine suite runs these
 * in its ROC and TFT shards.
 *
 * Fixture names (Units/UnitUI.slk): footman (hfoo), peasant (hpea), barracks (hbar), townhall (htow), keep (hkee),
 * marketplace (nmrk), and fixturetester (hTST), which is no retail name; Hpal has none.
 *
 * Covered:
 *   UnitId2String  — stock name, data-read name, null for an unnamed row, an unknown id and 0
 *   Null string    — == null, != "", concatenates as nothing, natives read it as ""
 *   Custom units   — custom_<rawcode> both ways, h000/H000 told apart, an edited stock unit keeps its name
 *   By-name        — CreateUnitByName, CreateUnitAtLocByName, GroupEnumUnitsOfType(Counted), IssueBuildOrder
 */

#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

/* Live units of one type and owner. */
static uint32_t names_count_units(uint32_t player, uint32_t class_id) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts)
        count += g_edicts[i].inuse && g_edicts[i].class_id == class_id && g_edicts[i].s.player == player;
    return count;
}

static edict_t *names_find_unit(uint32_t player, uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id && g_edicts[i].s.player == player)
            return g_edicts + i;
    return NULL;
}

/* UnitId2String reads the name column; Blizzard.j's UnitId2StringBJ relies on null for an id with no name. */
TEST(wc3_unit_names, unit_id_to_string_returns_the_unitui_name) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function TypeString takes integer id returns string\n"
        "  local string s = UnitId2String(id)\n"
        "  if (s != null) then\n"
        "    return s\n"
        "  endif\n"
        "  return \"\"\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(UnitId2String('hfoo') == \"footman\", \"stock name\")\n"
        "  call BJassAssert(UnitId2String('hTST') == \"fixturetester\", \"the name comes from the data\")\n"
        "  call BJassAssert(UnitId(UnitId2String('hkee')) == 'hkee', \"UnitId reads what UnitId2String writes\")\n"
        "  call BJassAssert(UnitId(\"FixtureTester\") == 'hTST', \"names compare without case\")\n"
        "  call BJassAssert(UnitId(\"hfoo\") == 0, \"a rawcode string is no name\")\n"
        "  call BJassAssert(UnitId(\"\") == 0, \"empty\")\n"
        "  call BJassAssert(UnitId2String('Hpal') == null, \"a row without a name\")\n"
        "  call BJassAssert(UnitId2String('zzzz') == null, \"an id that is no unit\")\n"
        "  call BJassAssert(UnitId2String(0) == null, \"zero\")\n"
        "  call BJassAssert(UnitId2String('zzzz') != \"\", \"null is not the empty string\")\n"
        "  call BJassAssert(\"type \" + UnitId2String('zzzz') == \"type \", \"null concatenates as nothing\")\n"
        "  call BJassAssert(StringLength(UnitId2String('zzzz')) == 0, \"a native reads null as empty\")\n"
        "  call BJassAssert(S2I(UnitId2String('zzzz')) == 0, \"S2I of null\")\n"
        "  call BJassAssert(TypeString('zzzz') == \"\", \"UnitId2StringBJ's null check\")\n"
        "  call BJassAssert(TypeString('hfoo') == \"footman\", \"UnitId2StringBJ passes a name on\")\n"
        "endfunction\n"));
}

/* A map's object-editor units have no name column of their own: retail names the copied row custom_<rawcode>.
 * Rawcodes keep their case, so 'h000' and 'H000' (a unit and a hero, common in maps) stay apart. */
TEST(wc3_unit_names, custom_units_are_named_by_their_rawcode) {
    float health = 420.0f;
    unitModification_t const edit = { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = &health };
    unitData_t original = {
        .originalUnitID = MAKEFOURCC('h','f','o','o'), .numbeOfModifications = 1,
        .modifications = (unitModification_t *)&edit
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','0') },
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','0') },
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .newUnitID = MAKEFOURCC('n','0','0','1') },
    };
    mapInfo_t mapinfo = {
        .num_originalUnits = 1, .originalUnits = &original,
        .num_userCreatedUnits = 3, .userCreatedUnits = custom
    };
    mapInfo_t const *saved = level.mapinfo;

    reset_entities();
    setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(UnitId2String('h000') == \"custom_h000\", \"a custom unit\")\n"
        "  call BJassAssert(UnitId2String('H000') == \"custom_H000\", \"its rawcode keeps its case\")\n"
        "  call BJassAssert(UnitId2String('hfoo') == \"footman\", \"an edited stock unit keeps its name\")\n"
        "  call BJassAssert(UnitId(\"custom_h000\") == 'h000', \"custom name\")\n"
        "  call BJassAssert(UnitId(\"custom_H000\") == 'H000', \"the rawcode's case picks h000 or H000\")\n"
        "  call BJassAssert(UnitId(\"CUSTOM_h000\") == 'h000', \"the prefix compares without case\")\n"
        "  call BJassAssert(UnitId(\"custom_N001\") == 'n001', \"without an exact rawcode, case is ignored\")\n"
        "  call BJassAssert(UnitId(\"footman\") == 'hfoo', \"the base keeps its name\")\n"
        "  call BJassAssert(UnitId(\"h000\") == 0, \"a custom rawcode string is no name\")\n"
        "  call BJassAssert(UnitId(\"custom_hfoo\") == 0, \"a stock unit has no custom name\")\n"
        "  call CreateUnitByName(Player(0), \"custom_h000\", 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"custom_h000\", true, false) == 1, \"typed count\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"footman\", true, false) == 0, \"not the base type\")\n"
        "endfunction\n"));
    T_EQ(names_count_units(0, MAKEFOURCC('h','0','0','0')), 1);
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
}

/* CreateUnit with the type named by its UnitUI name; a name no unit has creates nothing and gives null. */
TEST(wc3_unit_names, create_unit_by_name_spawns_the_named_type) {
    edict_t *footman, *peasant;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit a = CreateUnitByName(Player(0), \"footman\", 96.0, 32.0, 90.0)\n"
        "  local unit b = CreateUnitAtLocByName(Player(1), \"Peasant\", Location(-64.0, 128.0), 180.0)\n"
        "  call BJassAssert(GetUnitTypeId(a) == 'hfoo', \"CreateUnitByName type\")\n"
        "  call BJassAssert(GetUnitTypeId(b) == 'hpea', \"CreateUnitAtLocByName type\")\n"
        "  call BJassAssert(CreateUnitByName(Player(0), \"hfoo\", 0.0, 0.0, 0.0) == null, \"a rawcode is no name\")\n"
        "  call BJassAssert(CreateUnitByName(Player(0), \"no such unit\", 0.0, 0.0, 0.0) == null, \"unknown\")\n"
        "  call BJassAssert(CreateUnitAtLocByName(Player(0), \"hpea\", Location(0.0, 0.0), 0.0) == null, \"AtLoc\")\n"
        "  call BJassAssert(CreateUnitByName(null, \"footman\", 0.0, 0.0, 0.0) == null, \"no player\")\n"
        "  call BJassAssert(CreateUnitAtLocByName(Player(0), \"footman\", null, 0.0) == null, \"no location\")\n"
        "endfunction\n"));
    T_EQ(names_count_units(0, MAKEFOURCC('h','f','o','o')), 1);
    T_EQ(names_count_units(0, MAKEFOURCC('h','p','e','a')), 0);
    T_EQ(names_count_units(1, MAKEFOURCC('h','p','e','a')), 1);
    footman = names_find_unit(0, MAKEFOURCC('h','f','o','o'));
    peasant = names_find_unit(1, MAKEFOURCC('h','p','e','a'));
    T_NOT_NULL(footman);
    T_NOT_NULL(peasant);
    if (!footman || !peasant) return;
    T_FEQ(footman->s.origin.x, 96.0f, 0.001f);
    T_FEQ(footman->s.origin.y, 32.0f, 0.001f);
    T_FEQ(peasant->s.origin.x, -64.0f, 0.001f);
    T_FEQ(peasant->s.origin.y, 128.0f, 0.001f);
}

/* Every owner's units of the named type pass the filter; Blizzard.j's stock update asks for "marketplace". */
TEST(wc3_unit_names, group_enum_units_of_type_collects_every_owner) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer counted = 0\n"
        "endglobals\n"
        "function CountEnum takes nothing returns nothing\n"
        "  set counted = counted + 1\n"
        "endfunction\n"
        "function Count takes group g returns integer\n"
        "  set counted = 0\n"
        "  call ForGroup(g, function CountEnum)\n"
        "  call GroupClear(g)\n"
        "  return counted\n"
        "endfunction\n"
        "function OwnedByFirst takes nothing returns boolean\n"
        "  return GetOwningPlayer(GetFilterUnit()) == Player(0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(1), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hpea', 192.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(1), 'nmrk', 512.0, 512.0, 0.0)\n"
        "  call GroupEnumUnitsOfType(g, \"Footman\", null)\n"
        "  call BJassAssert(Count(g) == 3, \"every owner's footmen\")\n"
        "  call GroupEnumUnitsOfType(g, \"footman\", Condition(function OwnedByFirst))\n"
        "  call BJassAssert(Count(g) == 2, \"the filter decides\")\n"
        "  call GroupEnumUnitsOfType(g, \"marketplace\", null)\n"
        "  call BJassAssert(GetUnitTypeId(FirstOfGroup(g)) == 'nmrk', \"marketplace\")\n"
        "  call BJassAssert(Count(g) == 1, \"one marketplace\")\n"
        "  call GroupEnumUnitsOfType(g, \"hfoo\", null)\n"
        "  call BJassAssert(Count(g) == 0, \"a rawcode is no name\")\n"
        "  call GroupEnumUnitsOfTypeCounted(g, \"footman\", Condition(function OwnedByFirst), 1)\n"
        "  call BJassAssert(GetOwningPlayer(FirstOfGroup(g)) == Player(0), \"the limit counts accepted units\")\n"
        "  call BJassAssert(Count(g) == 1, \"counted\")\n"
        "  call GroupEnumUnitsOfTypeCounted(g, \"footman\", null, 5)\n"
        "  call BJassAssert(Count(g) == 3, \"a limit above the count\")\n"
        "  call GroupEnumUnitsOfTypeCounted(g, \"no such unit\", null, 5)\n"
        "  call BJassAssert(Count(g) == 0, \"unknown name\")\n"
        "endfunction\n"));
}

/* IssueBuildOrder names the building; the build itself is IssueBuildOrderById's G_IssueBuildOrder. */
TEST(wc3_unit_names, issue_build_order_resolves_the_building_name) {
    gameClient_t *client = &game.clients[0];
    UnitProfile_t profile = { .builds = "hbar" };
    uint32_t const barracks = MAKEFOURCC('h','b','a','r');
    edict_t *builder;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit testBuilder = null\n"
        "endglobals\n"
        "function issueBuild takes nothing returns nothing\n"
        "  call BJassAssert(not IssueBuildOrder(null, \"barracks\", 64.0, 64.0), \"no builder\")\n"
        "  call BJassAssert(not IssueBuildOrder(testBuilder, \"hbar\", 64.0, 64.0), \"a rawcode is no name\")\n"
        "  call BJassAssert(not IssueBuildOrder(testBuilder, \"footman\", 64.0, 64.0), \"not in Builds\")\n"
        "  call BJassAssert(IssueBuildOrder(testBuilder, \"Barracks\", 64.0, 64.0), \"the building's name\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set testBuilder = CreateUnit(Player(0), 'hpea', -128.0, -128.0, 0.0)\n"
        "endfunction\n"));
    builder = names_find_unit(0, MAKEFOURCC('h','p','e','a'));
    T_NOT_NULL(builder);
    if (!builder) return;
    builder->data.UnitProfile = &profile;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = G_UnitBalance(barracks)->goldCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = G_UnitBalance(barracks)->lumberCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    jass_callbyname(level.vm, "issueBuild", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(builder->orders->build_project, barracks);
    T_NOT_NULL(builder->goalentity);
    if (!builder->goalentity) return;
    T_FEQ(builder->goalentity->s.origin2.x, 64.0f, 0.001f);
    T_FEQ(builder->goalentity->s.origin2.y, 64.0f, 0.001f);
}

#endif /* BZ_TESTS */
