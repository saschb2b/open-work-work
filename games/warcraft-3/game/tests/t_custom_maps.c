#ifdef BZ_TESTS
/* Regression tests for contracts that popular custom maps rely on (docs/games/warcraft-3/custom-map-compatibility.md).
 * Each test recreates the map's construct in a small script; no test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include <string.h>
#include <time.h>

bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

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

#endif
