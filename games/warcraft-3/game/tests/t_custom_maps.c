#ifdef BZ_TESTS
/* Regression tests for contracts that popular custom maps rely on (docs/games/warcraft-3/custom-map-compatibility.md).
 * Each test recreates the map's construct in a small script; no test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
void setup_test_world(void);
void reset_entities(void);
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

/* Snapshot version 12 stores per-player values; a version 11 snapshot has no such encoding and must be rejected. */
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
    T_EQ(version, 12);
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    version = 11;
    memcpy(m.data + sizeof(uint32_t), &version, sizeof(version));
    m.offset = 0;
    T_ASSERT(!jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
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

/* Castle Fight v1.12 walls its lanes at start with SetTerrainPathable(x, y, WALKABILITY and FLYABILITY, false) every
 * 32 units, one pathing cell per call; DotA 6.78c asks IsTerrainPathable(x, y, WALKABILITY) and reads true as "a unit
 * cannot stand here" (its helper returns false then), as retail answers. Both natives were stubs: no wall was built,
 * and every point read as blocked. An edit changes the map's own terrain pathing, which movement and building read. */
TEST(wc3_custom_maps, terrain_pathable_edits_the_cell_and_answers_true_where_blocked) {
    vec2_t const wall = { 48, 48 }, site = { 16, 48 };
    uint8_t flags = 0;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function Reopen takes nothing returns nothing\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY, true)\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY), \"the cell is open again\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY), \"open ground answers false\")\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY, false)\n"
        "    call BJassAssert(IsTerrainPathable(40, 60, PATHING_TYPE_WALKABILITY), \"the whole 32-unit cell is a wall\")\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_FLYABILITY), \"flyers still pass\")\n"
        "    call BJassAssert(not IsTerrainPathable(80, 48, PATHING_TYPE_WALKABILITY), \"the next cell stays open\")\n"
        "    call SetTerrainPathable(16, 48, PATHING_TYPE_BUILDABILITY, false)\n"
        "    call BJassAssert(IsTerrainPathable(16, 48, PATHING_TYPE_BUILDABILITY), \"nothing may be built here\")\n"
        "    call BJassAssert(not IsTerrainPathable(16, 48, PATHING_TYPE_WALKABILITY), \"but units walk over it\")\n"
        "endfunction\n"));
    T_ASSERT(!CM_PointIsPathableForRadiusFlags(&wall, 0.0f, CM_PATHING_UNWALKABLE));
    T_ASSERT(CM_PointIsPathableForRadiusFlags(&wall, 0.0f, CM_PATHING_UNFLYABLE));
    T_ASSERT(CM_GetPathingFlagsAt(&site, &flags));
    T_EQ(flags, WC3_PATH_UNBUILDABLE);
    jass_callbyname(level.vm, "Reopen", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(CM_PointIsPathableForRadiusFlags(&wall, 0.0f, CM_PATHING_UNWALKABLE));
    setup_test_world();
}

/* Runs a script function that checks its globals with BJassAssert, and names the failed assertion. */
static bool check_jass(cstring_t func) {
    jass_callbyname(level.vm, func, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", func, jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

/* Wintermaul DV 4 starts every level when the creep player's food used "becomes Less than or equal to 0"
 * (TriggerRegisterPlayerStateEvent; retail TriggerStrings.txt words the event "becomes"): two seconds in it kills a
 * placeholder unit that uses 10 food, and later the last creep of a wave dying or leaking does the same. The native
 * registered nothing, so no level ever started. The event fires when the state enters the limit, through the frame
 * scheduler, and not again while it stays there; GetTriggerPlayer and GetEventPlayerState name the change. */
TEST(wc3_custom_maps, player_state_event_fires_when_the_state_becomes_the_limit) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer cleared = 0\n"
        "    integer rich = 0\n"
        "    unit holder = null\n"
        "endglobals\n"
        "function OnCleared takes nothing returns nothing\n"
        "    set cleared = cleared + 1\n"
        "    call BJassAssert(GetTriggerPlayer() == Player(11), \"the creep player changed\")\n"
        "    call BJassAssert(GetEventPlayerState() == PLAYER_STATE_RESOURCE_FOOD_USED, \"food used changed\")\n"
        "endfunction\n"
        "function OnRich takes nothing returns nothing\n"
        "    set rich = rich + 1\n"
        "    call BJassAssert(GetEventPlayerState() == PLAYER_STATE_RESOURCE_GOLD, \"gold changed\")\n"
        "endfunction\n"
        "function KillHolder takes nothing returns nothing\n"
        "    call KillUnit(holder)\n"
        "endfunction\n"
        "function NextWave takes nothing returns nothing\n"
        "    set holder = CreateUnit(Player(11), 'hfoo', 128, 0, 0)\n"
        "endfunction\n"
        "function LeakWave takes nothing returns nothing\n"
        "    call RemoveUnit(holder)\n"
        "endfunction\n"
        "function Pay takes nothing returns nothing\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + 600)\n"
        "endfunction\n"
        "function Cleared0 takes nothing returns nothing\n"
        "    call BJassAssert(cleared == 0, \"no change yet\")\n"
        "endfunction\n"
        "function Cleared1 takes nothing returns nothing\n"
        "    call BJassAssert(cleared == 1, \"the kill cleared the food once\")\n"
        "endfunction\n"
        "function Cleared2 takes nothing returns nothing\n"
        "    call BJassAssert(cleared == 2, \"the removal cleared it again\")\n"
        "endfunction\n"
        "function Rich1 takes nothing returns nothing\n"
        "    call BJassAssert(rich == 1, \"gold became 1000 or more once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    local trigger g = CreateTrigger()\n"
        "    set holder = CreateUnit(Player(11), 'hfoo', 0, 0, 0)\n"
        "    call TriggerRegisterPlayerStateEvent(t, Player(11), PLAYER_STATE_RESOURCE_FOOD_USED, LESS_THAN_OR_EQUAL, 0.00)\n"
        "    call TriggerAddAction(t, function OnCleared)\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 500)\n"
        "    call TriggerRegisterPlayerStateEvent(g, Player(0), PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 1000.00)\n"
        "    call TriggerAddAction(g, function OnRich)\n"
        "endfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    T_ASSERT(check_jass("Cleared0"));
    jass_callbyname(level.vm, "KillHolder", false);
    globals.RunFrame();
    T_ASSERT(check_jass("Cleared1"));
    globals.RunFrame();
    T_ASSERT(check_jass("Cleared1"));
    jass_callbyname(level.vm, "NextWave", false);
    globals.RunFrame();
    jass_callbyname(level.vm, "LeakWave", false);
    globals.RunFrame(); /* RemoveUnit frees the unit, and its food, at the end of this frame */
    globals.RunFrame();
    T_ASSERT(check_jass("Cleared2"));
    jass_callbyname(level.vm, "Pay", false);
    globals.RunFrame();
    T_ASSERT(check_jass("Rich1"));
    jass_callbyname(level.vm, "Pay", false);
    globals.RunFrame();
    T_ASSERT(check_jass("Rich1"));
    T_ASSERT(!jass_rterror_pending(level.vm));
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
    };
    unitModification_t giant_mods[] = {
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "Giant,Sapper" },
    };
    unitData_t custom[] = {
        { .originalUnitID = base_id, .newUnitID = MAKEFOURCC('h','0','0','1'), .numbeOfModifications = 2, .modifications = hall_mods },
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
        "ID;PWXL;N;EBB;Y3;X9\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
        "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
        "C;Y3;X5;K\"normal\"\nC;Y3;X6;K11\nC;Y3;X7;K90\nC;Y3;X8;K1.35\nC;Y3;X9;K500\nE\n";
    static char const data[] =
        "ID;PWXL;N;EBB;Y3;X3\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";
    int32_t const on = 1, off = 0, damage = 23, range = 600;
    float const cooldown = 0.9f, acquire = 700.0f;
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&on },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_string, .data = "ground,air" },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "pierce" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_string, .data = "instant" },
        { .modID = MAKEFOURCC('u','a','1','b'), .type = mod_int, .data = (void *)&damage },
        { .modID = MAKEFOURCC('u','a','1','r'), .type = mod_int, .data = (void *)&range },
        { .modID = MAKEFOURCC('u','a','1','c'), .type = mod_real, .data = (void *)&cooldown },
        { .modID = MAKEFOURCC('u','a','c','q'), .type = mod_real, .data = (void *)&acquire },
    };
    unitModification_t creep_mods[] = { { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&off } };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 8, .modifications = tower_mods },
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

/* Footmen Frenzy 5.4 gives every player of GetPlayersAll() a barracks that spawns footmen, and Footmen Frenzy 9.0
 * kills, every five seconds, the units of each player of GetPlayersAll() whose slot is not playing. Both rely on
 * ForceEnumPlayers taking the playable slots that are not empty, as 1.29.2's does (a player who left stays in): here it
 * took all sixteen, so empty slots and the neutral players got barracks, and FF 9.0 killed the Neutral Passive taverns
 * where heroes are bought. */
TEST(wc3_custom_maps, force_enum_players_takes_the_players_in_the_game) {
    mapPlayer_t slots[5] = {
        { .used = true, .playerType = kPlayerTypeHuman },
        { .used = true, .playerType = kPlayerTypeComputer },
        { .used = true, .playerType = kPlayerTypeNone }, /* an empty lobby slot */
        { .used = true, .playerType = kPlayerTypeHuman }, /* left below */
        { .used = true, .playerType = kPlayerTypeNeutral },
    };
    gameClient_t *passive = G_GetPlayerClientByNumber(PLAYER_NEUTRAL_PASSIVE);
    bool ok;

    setup_test_world();
    FOR_LOOP(i, 4) game.clients[i].mapplayer = slots + i;
    game.clients[3].jass.left = true;
    passive->mapplayer = slots + 4;
    ok = run_test_jass(
        "globals\n"
        "    force all = CreateForce()\n"
        "    integer barracks = 0\n"
        "endglobals\n"
        "function CreateBarracks takes nothing returns nothing\n"
        "    call CreateUnit(GetEnumPlayer(), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    set barracks = barracks + 1\n"
        "endfunction\n"
        "function KillAll takes nothing returns nothing\n"
        "    call KillUnit(GetEnumUnit())\n"
        "endfunction\n"
        "function CheckIfPlayersLeave takes nothing returns nothing\n"
        "    local group g = CreateGroup()\n"
        "    if GetPlayerSlotState(GetEnumPlayer()) != PLAYER_SLOT_STATE_PLAYING then\n"
        "        call GroupEnumUnitsOfPlayer(g, GetEnumPlayer(), null)\n"
        "        call ForGroup(g, function KillAll)\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local unit tavern = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 900.0, 0.0, 0.0)\n"
        "    call ForceEnumPlayers(all, null)\n"
        "    call BJassAssert(IsPlayerInForce(Player(0), all), \"the human is in the game\")\n"
        "    call BJassAssert(IsPlayerInForce(Player(1), all), \"the computer is in the game\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(2), all), \"an empty slot is not\")\n"
        "    call BJassAssert(IsPlayerInForce(Player(3), all), \"a player who left is\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(PLAYER_NEUTRAL_PASSIVE), all), \"Neutral Passive is not\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(GetPlayerNeutralAggressive()), all), \"Neutral Hostile is not\")\n"
        "    call ForForce(all, function CreateBarracks)\n"
        "    call BJassAssert(barracks == 3, \"a barracks for each player in the game\")\n"
        "    call ForForce(all, function CheckIfPlayersLeave)\n"
        "    call BJassAssert(GetWidgetLife(tavern) > 0.0, \"the tavern lives\")\n"
        "endfunction\n");
    FOR_LOOP(i, 4) game.clients[i].mapplayer = NULL;
    game.clients[3].jass.left = false;
    passive->mapplayer = NULL;
    T_ASSERT(ok);
}

#endif
