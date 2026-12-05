#ifdef BZ_TESTS
/* Regression tests for contracts that popular custom maps rely on (docs/games/warcraft-3/custom-map-compatibility.md).
 * Each test recreates the map's construct in a small script; no test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>
#include <time.h>

bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void CM_SetupTestWorldBounds(box2_t const *bounds);

/* The game files the asset tests serve: one 4x4 pathing texture, stored as .tga as in War3.mpq. Every name the game
 * asks for is counted, so a test can tell which names were read at all. */
static uint32_t asset_reads_tga, asset_reads_none;

static bool custom_maps_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    static uint8_t const tga[18 + 16] = { 0, 0, 3, [12] = 4, [14] = 4, [16] = 8, [18] = 0xff, [33] = 0xff };
    if (mode != GAME_ASSET_READ || !io || !path) return false;
    asset_reads_none += !strcasecmp(path, "none");
    if (strcasecmp(path, "PathTextures\\4x4Test.tga")) return false;
    asset_reads_tga++;
    io->bytes = malloc(sizeof(tga));
    memcpy(io->bytes, tga, sizeof(tga));
    io->size = sizeof(tga);
    return true;
}

/* Legion TD Mega 3.44 pasted trigger text with a UTF-8 byte order mark into its script, in front of a `function`
 * keyword in the middle of the file. Retail reads it as space; the parser stopped at it and the map ran no script. */
TEST(wc3_custom_maps, byte_order_mark_between_functions_reads_as_space) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer ran = 0\n"
        "endglobals\n"
        "\xEF\xBB\xBF" "function Helper takes nothing returns nothing\n"
        "    set ran = ran + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    call Helper()\n"
        "    call BJassAssert(ran == 1, \"helper after a byte order mark ran\")\n"
        "endfunction\n"));
}

/* Vampirism Fire 5.09 keeps GetLocalPlayer() in a local and passes it to DisplayTextToPlayer from a timer, where it
 * is null here; the native dereferenced it and the game crashed two seconds in. Every native below crashed the same
 * way on a null handle (found by calling each registered native with null arguments). They must do nothing. */
TEST(wc3_custom_maps, natives_ignore_null_handles) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call EnableTrigger(null)\n"
        "    call DisableTrigger(null)\n"
        "    call BJassAssert(not IsTriggerEnabled(null), \"a null trigger is not enabled\")\n"
        "    call BJassAssert(TriggerAddCondition(null, null) == null, \"no condition on a null trigger\")\n"
        "    call TriggerRemoveCondition(null, null)\n"
        "    call TriggerClearConditions(null)\n"
        "    call TriggerRemoveAction(null, null)\n"
        "    call TriggerClearActions(null)\n"
        "    call DisplayTextToPlayer(null, 0.0, 0.0, \"text\")\n"
        "    call DisplayTimedTextToPlayer(null, 0.0, 0.0, 5.0, \"text\")\n"
        "    call DisplayTimedTextFromPlayer(null, 0.0, 0.0, 5.0, \"text\")\n"
        "    call CameraSetupSetField(null, CAMERA_FIELD_ROTATION, 90.0, 0.0)\n"
        "    call CameraSetupSetField(CreateCameraSetup(), null, 90.0, 0.0)\n"
        "    call BJassAssert(CameraSetupGetField(null, CAMERA_FIELD_ROTATION) == 0.0, \"null setup reads 0\")\n"
        "    call CameraSetupSetDestPosition(null, 1.0, 2.0, 0.0)\n"
        "    call BJassAssert(CameraSetupGetDestPositionX(null) == 0.0, \"null setup x reads 0\")\n"
        "    call BJassAssert(CameraSetupGetDestPositionY(null) == 0.0, \"null setup y reads 0\")\n"
        "    call SetCineFilterBlendMode(null)\n"
        "    call SetCineFilterTexMapFlags(null)\n"
        "    call SetSoundDuration(null, 100)\n"
        "    call BJassAssert(GetSoundDuration(null) == 0, \"null sound lasts 0\")\n"
        "endfunction\n"));
}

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

/* Bleach vs One Piece and Legion TD read a board's title back; Legion TD, BattleShips and Troll and Elves clear their
 * boards before refilling them. Both natives were missing and ended the trigger that called them. */
TEST(wc3_custom_maps, multiboard_title_reads_back_and_clear_empties_the_board) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local multiboard mb = CreateMultiboard()\n"
        "    call MultiboardSetTitleText(mb, \"Kills\")\n"
        "    call BJassAssert(MultiboardGetTitleText(mb) == \"Kills\", \"title reads back\")\n"
        "    call MultiboardSetRowCount(mb, 3)\n"
        "    call MultiboardSetColumnCount(mb, 2)\n"
        "    call MultiboardClear(mb)\n"
        "    call BJassAssert(MultiboardGetRowCount(mb) == 0, \"clear removes the rows\")\n"
        "    call BJassAssert(MultiboardGetColumnCount(mb) == 0, \"clear removes the columns\")\n"
        "    call BJassAssert(MultiboardGetTitleText(mb) == \"Kills\", \"clear keeps the title\")\n"
        "    call BJassAssert(MultiboardGetTitleText(null) == \"\", \"a null board has no title\")\n"
        "    call MultiboardClear(null)\n"
        "    call DestroyMultiboard(mb)\n"
        "endfunction\n"));
}

/* Warlock 0.99c builds a 31-column board and DotA 6.78c a stats board of 1+(K2O+K3O)*2 = 21 columns and up to 29 rows;
 * boards stopped at 24 rows and 12 columns, so MultiboardGetItem failed on every cell beyond. Retail documents no
 * limit: the 1.29.2 World Editor GUI stops at 32 rows and 28 columns, and JASS goes past it. A resize keeps the cells
 * both sizes share and starts the new ones shown and empty. */
TEST(wc3_custom_maps, multiboard_takes_the_sizes_maps_ask_for) {
    multiboard_t *board;
    struct gmultiboardcell_s *cell;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    multiboard mb = null\n"
        "endglobals\n"
        "function Set takes integer row, integer col, string value returns nothing\n"
        "    local multiboarditem mi = MultiboardGetItem(mb, row, col)\n"
        "    call BJassAssert(mi != null, \"the cell exists\")\n"
        "    call MultiboardSetItemValue(mi, value)\n"
        "    call MultiboardReleaseItem(mi)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set mb = CreateMultiboard()\n"
        "    call MultiboardSetColumnCount(mb, 31)\n"
        "    call MultiboardSetRowCount(mb, 29)\n"
        "    call BJassAssert(MultiboardGetColumnCount(mb) == 31, \"31 columns\")\n"
        "    call BJassAssert(MultiboardGetRowCount(mb) == 29, \"29 rows\")\n"
        "    call Set(28, 30, \"last\")\n"
        "    call Set(2, 3, \"kept\")\n"
        "    call MultiboardSetColumnCount(mb, 5)\n"
        "    call MultiboardSetColumnCount(mb, 40)\n"
        "    call MultiboardSetRowCount(mb, 33)\n"
        "    call Set(32, 39, \"grown\")\n"
        "endfunction\n"));
    board = &level.multiboards[0];
    T_ASSERT(board->inuse);
    T_EQ(board->rows, 33u);
    T_EQ(board->cols, 40u);
    cell = G_MultiboardCell(board, 2, 3);
    T_NOT_NULL(cell);
    if (cell) T_STREQ(cell->value, "kept");
    cell = G_MultiboardCell(board, 28, 30);
    T_NOT_NULL(cell);
    if (cell) {
        T_STREQ(cell->value, "");
        T_ASSERT(cell->show_value && cell->show_icon);
    }
    cell = G_MultiboardCell(board, 32, 39);
    T_NOT_NULL(cell);
    if (cell) T_STREQ(cell->value, "grown");
    T_NULL(G_MultiboardCell(board, 33, 0));
    T_NULL(G_MultiboardCell(board, 0, 40));
}

/* DotA Allstars 6.61c and 6.78c build regions from more than 16 rectangles; the engine refused every rectangle past
 * the 16th, so units entering those parts of the map fired no trigger. Clearing a rectangle and the cell natives
 * (stubs before) take an area out or add one 32x32 cell; a later addition wins over an earlier clear. */
TEST(wc3_custom_maps, regions_take_any_number_of_rectangles_clears_and_cells) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local region r = CreateRegion()\n"
        "    local integer i = 0\n"
        "    loop\n"
        "        exitwhen i == 40\n"
        "        call RegionAddRect(r, Rect(i * 100.0, 0.0, i * 100.0 + 50.0, 50.0))\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    call BJassAssert(IsPointInRegion(r, 3925.0, 25.0), \"the 40th rectangle counts\")\n"
        "    call BJassAssert(not IsPointInRegion(r, 3975.0, 25.0), \"between rectangles is outside\")\n"
        "    call RegionClearRect(r, Rect(0.0, 0.0, 20.0, 20.0))\n"
        "    call BJassAssert(not IsPointInRegion(r, 10.0, 10.0), \"a cleared area is outside\")\n"
        "    call BJassAssert(IsPointInRegion(r, 30.0, 30.0), \"the rest of the rectangle stays\")\n"
        "    call RegionAddRect(r, Rect(0.0, 0.0, 10.0, 10.0))\n"
        "    call BJassAssert(IsPointInRegion(r, 5.0, 5.0), \"an area added after a clear counts\")\n"
        "    call BJassAssert(not IsPointInRegion(r, 15.0, 15.0), \"outside the new area the clear holds\")\n"
        "    call RegionAddCell(r, 1000.0, 1000.0)\n"
        "    call BJassAssert(IsPointInRegion(r, 995.0, 1020.0), \"the cell holding the point is added\")\n"
        "    call BJassAssert(not IsPointInRegion(r, 1030.0, 1000.0), \"the next cell is not\")\n"
        "    call RegionClearCellAtLoc(r, Location(1000.0, 1000.0))\n"
        "    call BJassAssert(not IsPointInRegion(r, 995.0, 1020.0), \"the cell is cleared again\")\n"
        "    call RegionAddRect(null, Rect(0.0, 0.0, 1.0, 1.0))\n"
        "    call RegionAddCell(r, 0.0, 0.0)\n"
        "    call RemoveRegion(r)\n"
        "endfunction\n"));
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

/* Troll and Elves syncs its game cache between TriggerSyncStart and TriggerSyncReady. One authoritative script has
 * no other player's game to wait for, so the actions after them must run. */
TEST(wc3_custom_maps, trigger_sync_calls_return_at_once) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer after = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    call TriggerSyncStart()\n"
        "    call TriggerSyncReady()\n"
        "    set after = 1\n"
        "    call BJassAssert(after == 1, \"actions after the sync run\")\n"
        "endfunction\n"));
}

/* DotA Allstars 6.61c keeps a pool of 120 groups made in a row at init and releases one by its index, `H2I(g) - H2I
 * (first)`, where H2I is the return bug: `function H2I takes handle h returns integer` / `return h` / `return 0`.
 * The VM returned the handle itself, arithmetic read it as 0, no group was ever released, and once the pool ran dry
 * its taker looped past the op limit on every call (146 threads ended in 1200 frames). The returned integer is the
 * handle's id, the one GetHandleId gives; the sync call path (a trigger condition) must agree with a thread. */
TEST(wc3_custom_maps, return_bug_turns_a_handle_into_its_id) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    group array pool\n"
        "    boolean array taken\n"
        "    integer first = 0\n"
        "    integer next = 0\n"
        "    integer released = 0\n"
        "    boolean ok = false\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n"
        "    return h\n"
        "    return 0\n"
        "endfunction\n"
        "function Take takes nothing returns group\n"
        "    local integer i = next\n"
        "    loop\n"
        "        exitwhen i == next - 1\n"
        "        if not taken[i] then\n"
        "            set next = i + 1\n"
        "            if next == 8 then\n"
        "                set next = 0\n"
        "            endif\n"
        "            set taken[i] = true\n"
        "            return pool[i]\n"
        "        endif\n"
        "        set i = i + 1\n"
        "        if i == 8 then\n"
        "            set i = 0\n"
        "        endif\n"
        "    endloop\n"
        "    return null\n"
        "endfunction\n"
        "function Release takes group g returns nothing\n"
        "    local integer i = H2I(g) - first\n"
        "    if i >= 0 and i < 8 then\n"
        "        set taken[i] = false\n"
        "        set next = i\n"
        "        set released = released + 1\n"
        "    endif\n"
        "endfunction\n"
        "function SameIdInCondition takes nothing returns boolean\n"
        "    set ok = H2I(pool[3]) == GetHandleId(pool[3])\n"
        "    return ok\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local integer i = 0\n"
        "    local trigger t = CreateTrigger()\n"
        "    loop\n"
        "        exitwhen i == 8\n"
        "        set pool[i] = CreateGroup()\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    set first = H2I(pool[0])\n"
        "    call BJassAssert(first == GetHandleId(pool[0]), \"the return bug gives the handle id\")\n"
        "    call BJassAssert(H2I(pool[7]) - first == 7, \"groups made in a row have ids in a row\")\n"
        "    call BJassAssert(H2I(null) == 0, \"a null handle is 0\")\n"
        "    set i = 0\n"
        "    loop\n"
        "        exitwhen i == 50\n"
        "        call Release(Take())\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    call BJassAssert(released == 50, \"every group taken from the pool is released\")\n"
        "    call TriggerAddCondition(t, Condition(function SameIdInCondition))\n"
        "    call BJassAssert(TriggerEvaluate(t) and ok, \"a condition gets the same id\")\n"
        "endfunction\n"));
}

/* Legend of the Dragon sets heroes to level 2900 at init, Dark Deeds makes 4400 units in one frame and JDay stacks
 * circles of power: each publishes thousands of events in one burst. Retail runs their triggers inside the call;
 * they wait in the event queue here, and a queue of 4096 dropped the rest. The queue grows, so every level-up of
 * 240 heroes raised to the fixture's MaxHeroLevel 10 (4320 events) reaches both triggers in the frame that drains. */
TEST(wc3_custom_maps, event_burst_past_the_queue_size_reaches_every_trigger) {
    reset_entities();
    setup_test_world();
    G_FreeEventQueue();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer player_levels = 0\n"
        "    integer unit_levels = 0\n"
        "endglobals\n"
        "function OnPlayerLevel takes nothing returns nothing\n"
        "    set player_levels = player_levels + 1\n"
        "endfunction\n"
        "function OnUnitLevel takes nothing returns nothing\n"
        "    set unit_levels = unit_levels + 1\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(player_levels == 240 * 9, \"every level reached the player-unit trigger\")\n"
        "    call BJassAssert(unit_levels == 240 * 9, \"every level reached the unit trigger\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger p = CreateTrigger()\n"
        "    local trigger u = CreateTrigger()\n"
        "    local unit hero\n"
        "    local integer i = 0\n"
        "    call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_HERO_LEVEL, null)\n"
        "    call TriggerAddAction(p, function OnPlayerLevel)\n"
        "    call TriggerAddAction(u, function OnUnitLevel)\n"
        "    loop\n"
        "        exitwhen i == 240\n"
        "        set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "        call TriggerRegisterUnitEvent(u, hero, EVENT_UNIT_HERO_LEVEL)\n"
        "        call SetHeroLevel(hero, 10, false)\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "endfunction\n"));
    T_ASSERT(level.events.write - level.events.read > EVENT_QUEUE_MIN);
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
    T_EQ(level.events.read, level.events.write);
    jass_callbyname(level.vm, "Check", true);
    jass_runevents(level.vm);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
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

/* Legend of the Dragon keeps thousands of trigger threads asleep while its events queue thousands of actions; the
 * VM appended each action by walking every sleeping thread. It keeps the list's tail now: a finished thread that was
 * the tail leaves it, and the threads queued after it still run, behind the sleeper. */
TEST(wc3_custom_maps, threads_queued_behind_a_sleeping_thread_all_run) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer bumps = 0\n"
        "endglobals\n"
        "function Sleeper takes nothing returns nothing\n"
        "    call TriggerSleepAction(1000.0)\n"
        "    set bumps = -1000\n"
        "endfunction\n"
        "function Bump takes nothing returns nothing\n"
        "    set bumps = bumps + 1\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, bumps)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerAddAction(t, function Sleeper)\n"
        "    call TriggerExecute(t)\n"
        "endfunction\n"));
    FOR_LOOP(i, 3) {
        jass_callbyname(level.vm, "Bump", true);
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 3);
}

/* The messages one player's machine shows, oldest first, joined with '|' for one comparison. */
static cstring_t player_messages(uint32_t number) {
    static char text[1024];
    messageLog_t const *log = &game.clients[number].message_log;
    text[0] = '\0';
    FOR_LOOP(i, log->count) {
        if (i) strncat(text, "|", sizeof(text) - strlen(text) - 1);
        strncat(text, log->entries[(log->first + i) % WC3_MESSAGE_LOG_MAX_ENTRIES], sizeof(text) - strlen(text) - 1);
    }
    return text;
}

/* Vampirism Fire 5.09 keeps GetLocalPlayer() and GetPlayerId(GetLocalPlayer()) in locals and reads its per-player
 * tables through them (tips, kick votes, timed messages); DotA keeps GetPlayerId(GetLocalPlayer()) in a global and
 * colours from per-player arrays. Retail runs the script on every machine with its own local player, so each machine
 * reads its own row. Here the stored value was null and every one of those messages went to nobody. */
TEST(wc3_custom_maps, stored_local_player_values_differ_per_player) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer array side\n"
        "    integer array colour\n"
        "    integer localId = -1\n"
        "    player localPlayer = null\n"
        "endglobals\n"
        "function Tip takes nothing returns nothing\n"
        "    local player p = GetLocalPlayer()\n"
        "    local integer pL = GetPlayerId(GetLocalPlayer())\n"
        "    if side[pL] == 1 then\n"
        "        call DisplayTextToPlayer(p, 0, 0, \"human\")\n"
        "    endif\n"
        "    if p == Player(2) then\n"
        "        call DisplayTextToPlayer(p, 0, 0, \"third\")\n"
        "    endif\n"
        "    call DisplayTextToPlayer(p, 0, 0, \"all \" + I2S(pL))\n"
        "endfunction\n"
        "function Remember takes nothing returns nothing\n"
        "    set localId = GetPlayerId(GetLocalPlayer())\n"
        "    set localPlayer = GetLocalPlayer()\n"
        "endfunction\n"
        "function Later takes nothing returns nothing\n"
        "    local integer c = colour[localId]\n"
        "    if GetLocalPlayer() == localPlayer and c > 0 then\n"
        "        call DisplayTextToPlayer(localPlayer, 0, 0, \"colour \" + I2S(c))\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set side[0] = 1\n"
        "    set side[1] = 1\n"
        "    set colour[1] = 7\n"
        "    call Tip()\n"
        "    call Remember()\n"
        "    call BJassAssert(localId >= 0 and localId < 16, \"every player has its own id\")\n"
        "    call ExecuteFunc(\"Later\")\n"
        "endfunction\n"));
    T_STREQ(player_messages(0), "human|all 0");
    T_STREQ(player_messages(1), "human|all 1|colour 7");
    T_STREQ(player_messages(2), "third|all 2");
    T_STREQ(player_messages(3), "all 3");
    T_NULL(currentplayer);
}

/* DotA 6.61c picks a colour with `elseif GetLocalPlayer()==NF0 or GetLocalPlayer()==NG0`, Legion TD and Island Defense
 * end their local-player ifs with an else. The players a condition rejects must take the next branch, in the
 * coroutine's statements and in a function called from an expression alike. */
TEST(wc3_custom_maps, local_player_if_takes_its_elseif_and_else) {
    T_ASSERT(run_test_jass(
        "function Branch takes string where returns boolean\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" zero\")\n"
        "    elseif GetLocalPlayer() == Player(1) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" one\")\n"
        "    else\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" other\")\n"
        "    endif\n"
        "    return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local boolean b\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main zero\")\n"
        "    elseif GetLocalPlayer() == Player(1) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main one\")\n"
        "    else\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main other\")\n"
        "    endif\n"
        "    set b = Branch(\"expr\")\n"
        "endfunction\n"));
    T_STREQ(player_messages(0), "main zero|expr zero");
    T_STREQ(player_messages(1), "main one|expr one");
    T_STREQ(player_messages(5), "main other|expr other");
}

/* A local-player if inside another one (Blizzard.j's SmartCameraPanBJ calls helpers that test the local player
 * again) is already in that player's context and must stay there. The inner test used to rerun every player and
 * leave the shared context behind, so the rest of the outer branch reached nobody. */
TEST(wc3_custom_maps, nested_local_player_if_keeps_the_players_context) {
    T_ASSERT(run_test_jass(
        "function Inner takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"inner\")\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local integer d = 0\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call Inner()\n"
        "        if GetLocalPlayer() == Player(2) then\n"
        "            set d = 5\n"
        "        endif\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"after \" + I2S(d))\n"
        "    endif\n"
        "    call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"shared \" + I2S(d))\n"
        "endfunction\n"));
    T_STREQ(player_messages(2), "inner|after 5|shared 5");
    T_STREQ(player_messages(0), "shared 0");
}

/* A wait inside a local-player branch would desync retail. The VM keeps its behaviour from before per-player values:
 * the wait ends the branch, players after the one that waited skip it, and the thread resumes after the if in the
 * shared context. */
TEST(wc3_custom_maps, wait_inside_local_player_branch_ends_the_branch) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(1) or GetLocalPlayer() == Player(3) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"before\")\n"
        "        call TriggerSleepAction(0.0)\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"skipped\")\n"
        "    endif\n"
        "    call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"after\")\n"
        "endfunction\n"));
    jass_runevents(level.vm);
    T_STREQ(player_messages(1), "before|after");
    T_STREQ(player_messages(3), "after");
    T_STREQ(player_messages(0), "after");
    T_NULL(currentplayer);
}

/* Per-player locals and globals alive across a wait survive a save: Vampirism Fire's timers hold
 * GetPlayerId(GetLocalPlayer()) in locals while they sleep. */
TEST(wc3_custom_maps, per_player_values_survive_a_save_across_a_wait) {
    cstring_t filename = Test_TempPath("wc3-per-player-save-test.bin");
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer tens = 0\n"
        "    player who = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    local integer pL = GetPlayerId(GetLocalPlayer())\n"
        "    set tens = pL * 10\n"
        "    set who = GetLocalPlayer()\n"
        "    call TriggerSleepAction(0.0)\n"
        "    call DisplayTextToPlayer(who, 0, 0, I2S(pL + tens))\n"
        "endfunction\n"
        "function mutate takes nothing returns nothing\n"
        "    set tens = 0\n"
        "    set who = null\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(filename));
    jass_callbyname(level.vm, "mutate", false);
    T_ASSERT(ReadGame(filename));
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_STREQ(player_messages(0), "0");
    T_STREQ(player_messages(2), "22");
    T_STREQ(player_messages(7), "77");
    remove(filename);
}

typedef struct {
    uint8_t data[1 << 16];
    uint32_t size, offset;
} memorySnapshot_t;

static bool memory_snapshot_write(void *context, void *data, uint32_t size) {
    memorySnapshot_t *m = context;
    if (m->size + size > sizeof(m->data)) return false;
    memcpy(m->data + m->size, data, size);
    m->size += size;
    return true;
}

static bool memory_snapshot_read(void *context, void *data, uint32_t size) {
    memorySnapshot_t *m = context;
    if (m->offset + size > m->size) return false;
    memcpy(data, m->data + m->offset, size);
    m->offset += size;
    return true;
}

/* Snapshot version 12 stores per-player values and 13 the return-bug handle table; a version 11 snapshot has neither
 * and a version 12 snapshot no table, so both are rejected. */
TEST(wc3_custom_maps, jass_snapshot_before_per_player_values_is_rejected) {
    static memorySnapshot_t m;
    uint32_t version;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer localId = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set localId = GetPlayerId(GetLocalPlayer())\n"
        "endfunction\n"));
    m.size = m.offset = 0;
    T_ASSERT(jass_writesnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_write }));
    memcpy(&version, m.data + sizeof(uint32_t), sizeof(version));
    T_EQ(version, 13);
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    for (version = 11; version <= 12; version++) {
        memcpy(m.data + sizeof(uint32_t), &version, sizeof(version));
        m.offset = 0;
        T_ASSERT(!jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    }
}

/* An accepted limit: a native that changes one shared object, given a per-player argument, runs once per player and
 * the object keeps the last player's value (retail keeps one title per machine). DotA titles its multiboard so. */
TEST(wc3_custom_maps, shared_object_given_per_player_value_keeps_the_last_players) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local multiboard mb = CreateMultiboard()\n"
        "    call MultiboardSetTitleText(mb, \"player \" + I2S(GetPlayerId(GetLocalPlayer())))\n"
        "    call BJassAssert(MultiboardGetTitleText(mb) == \"player 15\", \"the last player's title stays\")\n"
        "endfunction\n"));
}

/* Retail data writes "no asset" as "", "_", "-" or "none" (Doodads.slk pathTex, DestructableData.slk shadow); maps
 * write dummy-unit models ".mdl", " .mdl" and "none.mdl" and missile art "_.mdl". A directory makes a real path. */
TEST(wc3_custom_maps, no_asset_spellings_name_nothing) {
    static cstring_t const none[] = { "", "_", "-", "none", "NONE", ".mdl", " .mdl", " ", "none.mdl", "_.mdl", "-.blp" };
    static cstring_t const real[] = { "Units\\none.mdl", "PathTextures\\4x4SimpleSolid.blp", "nonesuch.mdl", "x" };
    FOR_LOOP(i, sizeof(none) / sizeof(*none)) T_ASSERT(W3_AssetPath(none[i]) == NULL);
    FOR_LOOP(i, sizeof(real) / sizeof(*real)) T_ASSERT(W3_AssetPath(real[i]) == real[i]);
    T_ASSERT(W3_AssetPath(NULL) == NULL);
}

/* Footman War and TreeTag author their buildings' pathing texture as "PathTextures\4x4SimpleSolid.blp"; the archives
 * hold only the .tga, which retail reads (its own WorldEditData.txt names 16x16Simple.blp the same way). The building
 * had no footprint. Island Defense and BattleShips place doodads whose stock pathTex is "none": nothing to read. */
TEST(wc3_custom_maps, pathing_texture_named_blp_reads_the_tga_and_none_reads_nothing) {
    static char const unit_data[] =
        "ID;PWXL;N;EBB;Y4;X2\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"pathTex\"\n"
        "C;Y2;X1;K\"hbar\"\nC;Y2;X2;K\"PathTextures\\4x4Test.blp\"\n"
        "C;Y3;X1;K\"hhou\"\nC;Y3;X2;K\"none\"\n"
        "C;Y4;X1;K\"hfoo\"\nE\n";
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;
    slkTestData_t *rows = parse_slk_string(unit_data), *old_rows;
    edict_t *barracks = NULL, *farm = NULL;
    bool ok;

    setup_test_world();
    old_rows = G_SetSLKRows("UnitData", rows);
    gi.AccessAsset = custom_maps_access_asset;
    asset_reads_tga = asset_reads_none = 0;
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateUnit(Player(0), 'hbar', 0.0, 0.0, 270.0)\n"
        "    call CreateUnit(Player(0), 'hhou', 512.0, 0.0, 270.0)\n"
        "endfunction\n");
    gi.AccessAsset = old_access;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','b','a','r')) barracks = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','h','o','u')) farm = ent;
    G_SetSLKRows("UnitData", old_rows);
    free_slk_rows(rows);
    T_ASSERT(ok);
    T_NOT_NULL(barracks);
    T_NOT_NULL(farm);
    if (!barracks || !farm) return;
    T_NOT_NULL(barracks->pathtex);
    T_EQ(barracks->pathtex ? barracks->pathtex->width : 0, 4);
    T_EQ(asset_reads_tga, 1);
    T_ASSERT(farm->pathtex == NULL);
    T_EQ(asset_reads_none, 0);
}

/* DotA 6.78c shows its bird effect to allies and calls AddSpecialEffect("", x, y) for everyone else; Castle Fight
 * does the same with ".mdl" and destroys the effects six seconds later. Retail returns a live effect that shows
 * nothing. Here "" gave a null effect and ".mdl" was freed a frame later, so the later DestroyEffect missed. */
TEST(wc3_custom_maps, special_effect_without_a_model_lives_until_destroyed) {
    vec2_t const point = { 64.0f, 64.0f };
    edict_t *blank, *dot, *oneshot;

    setup_test_world();
    blank = G_SpawnModelEffect("", &point, NULL, NULL, false);
    dot = G_SpawnModelEffect(".mdl", &point, NULL, NULL, false);
    oneshot = G_SpawnModelEffect("none.mdl", &point, NULL, NULL, true);
    T_NOT_NULL(blank);
    T_NOT_NULL(dot);
    T_ASSERT(oneshot == NULL);
    if (!blank || !dot) return;
    T_EQ(blank->s.model, 0);
    T_EQ(dot->s.model, 0);
    FOR_LOOP(i, 5) G_RunEntities();
    T_ASSERT(blank->inuse && dot->inuse);
    G_DestroyEffect(blank);
    G_DestroyEffect(dot);
    T_ASSERT(!blank->inuse && !dot->inuse);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local effect e = AddSpecialEffect(\"\", 0.0, 0.0)\n"
        "    local effect f = AddSpecialEffectTarget(\".mdl\", CreateUnit(Player(0), 'hfoo', 0, 0, 0), \"origin\")\n"
        "    call BJassAssert(e != null, \"an effect without a model is an effect\")\n"
        "    call BJassAssert(f != null, \"an attached effect without a model is an effect\")\n"
        "    call DestroyEffect(e)\n"
        "    call DestroyEffect(f)\n"
        "endfunction\n"));
}

/* Sheep Tag AI Kilroy 2.0 rebuilds its board with CreateLeaderboardBJ on every rescue and never destroys the old
 * one. Retail keeps every board and shows each player the one last set for it; creation failed after 32 here.
 * Rescue is CreateLeaderboardBJ's body from Blizzard.j for one player. A destroyed board's slot is reused. */
TEST(wc3_custom_maps, leaderboards_have_no_count_limit) {
    leaderboard_t *shown;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    leaderboard first = null\n"
        "    leaderboard last = null\n"
        "endglobals\n"
        "function Rescue takes integer n returns leaderboard\n"
        "    local leaderboard lb = CreateLeaderboard()\n"
        "    call LeaderboardSetLabel(lb, \"Rescues \" + I2S(n))\n"
        "    call PlayerSetLeaderboard(Player(0), lb)\n"
        "    call LeaderboardDisplay(lb, true)\n"
        "    return lb\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local integer i = 0\n"
        "    loop\n"
        "        exitwhen i == 40\n"
        "        set last = Rescue(i)\n"
        "        call BJassAssert(last != null, \"every board is created\")\n"
        "        if i == 0 then\n"
        "            set first = last\n"
        "        endif\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    call BJassAssert(PlayerGetLeaderboard(Player(0)) == last, \"the player is shown the newest board\")\n"
        "    call BJassAssert(LeaderboardGetLabelText(first) == \"Rescues 0\", \"older boards are kept\")\n"
        "    call DestroyLeaderboard(first)\n"
        "    set first = CreateLeaderboard()\n"
        "    call BJassAssert(first != null, \"a board after a destroy\")\n"
        "    call BJassAssert(LeaderboardGetLabelText(first) == \"\", \"the reused slot starts empty\")\n"
        "    call BJassAssert(PlayerGetLeaderboard(Player(0)) == last, \"the shown board stays\")\n"
        "endfunction\n"));
    T_EQ(ARRAY_COUNT(level.leaderboards), 40);
    T_NOT_NULL(shown = G_PlayerLeaderboard(0));
    T_STREQ(shown->label, "Rescues 39");
    T_ASSERT(shown->displayed_clients & 1u);
}

typedef struct { uint8_t *cells; } blightMirror_t;
static void blight_mirror_run(uint32_t index, uint8_t value, uint32_t count, void *ctx) {
    memset(((blightMirror_t *)ctx)->cells + index, value, count);
}

/* Set the world to tiles_x by tiles_y 128-unit tiles, as war3map.w3e's corner grid does, and rebuild Blight on it. */
static void blight_on_tiles(uint32_t tiles_x, uint32_t tiles_y) {
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -30720.0f, -1536.0f },
        .max = { -30720.0f + tiles_x * 128.0f, -1536.0f + tiles_y * 128.0f }));
    G_BlightInit();
}

/* Gaias Retaliation is 480x256 tiles (war3map.w3e has 481x257 corners), so its 32-unit Blight grid is 1920x1024
 * cells. The client capped terrain-mask grids at 1024x1024 and rejected every chunk the server sent for it as invalid
 * RLE. Every chunk of the plane must stay inside the shared TERRAIN_MASK_MAX_CELLS contract and decode back to the
 * server's grid; the largest map (480x480 tiles) fits too, and a grid past the contract is refused at init. */
TEST(wc3_custom_maps, blight_grid_of_a_480_tile_map_reaches_the_client) {
    static uint8_t mirror[1920 * 1024];
    uint8_t data[sizeof(terrainMaskChunk_t) + 1024];
    terrainMaskChunk_t chunk;
    edict_t *ent = &g_edicts[0];
    uint32_t sent = 0, packets = 0;

    setup_test_world();
    blight_on_tiles(480, 256);
    T_EQ(level.blight.width, 1920u); T_EQ(level.blight.height, 1024u);
    T_ASSERT(level.blight.cells);
    level.blight.cells[0] = level.blight.cells[1919] = level.blight.cells[1920 * 1024 - 1] = 1;
    ent->client = &game.clients[0];
    game.clients[0].connected = true;
    game.clients[0].ps.number = 0;
    G_BlightMarkClientFull(ent);
    memset(mirror, 0, sizeof(mirror));
    while (packets < 1024 && (sent = G_BlightWriteDatagram(ent, data, sizeof(data)))) {
        uint32_t bits;
        memcpy(&chunk, data, sizeof(chunk));
        bits = (uint32_t)chunk.width * chunk.row_count;
        T_ASSERT((uint32_t)chunk.width * chunk.height <= TERRAIN_MASK_MAX_CELLS);
        T_ASSERT(MSG_ValidateRLE(data + sizeof(chunk), chunk.payload_bytes, bits));
        T_EQ(MSG_DecodeRLE(data + sizeof(chunk), chunk.payload_bytes, bits, blight_mirror_run,
            &(blightMirror_t){ mirror + chunk.first_row * chunk.width }), bits);
        if (chunk.first_row + chunk.row_count == chunk.height) break;
        packets++;
    }
    T_ASSERT(sent);
    T_ASSERT(!memcmp(mirror, level.blight.cells, sizeof(mirror)));

    blight_on_tiles(480, 480);
    T_EQ(level.blight.width * level.blight.height, 1920u * 1920u);
    T_ASSERT(level.blight.cells);
    T_ASSERT(level.blight.width * level.blight.height <= TERRAIN_MASK_MAX_CELLS);
    blight_on_tiles(513, 512);
    T_ASSERT(!level.blight.cells);

    ent->client = NULL;
    game.clients[0].connected = false;
    setup_test_world();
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

#endif
