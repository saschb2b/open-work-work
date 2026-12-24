#ifdef BZ_TESTS
/* Regression tests for contracts that popular custom maps rely on (docs/games/warcraft-3/custom-map-compatibility.md).
 * Each test recreates the map's construct in a small script; no test names a map or reads its archive. How scripts run
 * and their per-player values are in t_custom_maps_jass.c, unit data in t_custom_maps_units.c, the naval maps in
 * t_custom_maps_naval.c. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
void setup_test_world(void);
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

/* UltiFootsSE .66b fills its kill board with MultiboardSetItemsValue(m, "0"), and maps set every cell's icon and
 * value colour the same way; the three whole-board setters were not registered, so the script stopped there. */
TEST(wc3_custom_maps, multiboard_sets_every_item_at_once) {
    multiboard_t *board;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local multiboard mb = CreateMultiboard()\n"
        "    call MultiboardSetRowCount(mb, 3)\n"
        "    call MultiboardSetColumnCount(mb, 2)\n"
        "    call MultiboardSetItemsValue(mb, \"0\")\n"
        "    call MultiboardSetItemsValueColor(mb, 255, 204, 0, 255)\n"
        "    call MultiboardSetItemsIcon(mb, \"ReplaceableTextures\\\\CommandButtons\\\\BTNFootman.blp\")\n"
        "    call MultiboardSetItemsValue(null, \"1\")\n"
        "endfunction\n"));
    board = &level.multiboards[0];
    T_ASSERT(board->inuse);
    FOR_LOOP(row, 3) FOR_LOOP(col, 2) {
        struct gmultiboardcell_s const *cell = G_MultiboardCell(board, row, col);
        T_NOT_NULL(cell);
        if (!cell) continue;
        T_STREQ(cell->value, "0");
        T_ASSERT(cell->value_color_set);
        T_EQ(cell->value_color.r, 255); T_EQ(cell->value_color.g, 204); T_EQ(cell->value_color.b, 0);
        T_ASSERT(strstr(cell->icon, "BTNFootman.blp"));
    }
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
        "    call RegionClearRect(r, Rect(0.0, 0.0, 20.0, 50.0))\n"
        "    call BJassAssert(not IsPointInRegion(r, 10.0, 10.0), \"a cleared area is outside\")\n"
        "    call BJassAssert(IsPointInRegion(r, 40.0, 30.0), \"the neighbouring cell stays\")\n"
        "    call RegionAddRect(r, Rect(0.0, 0.0, 10.0, 10.0))\n"
        "    call BJassAssert(IsPointInRegion(r, 5.0, 5.0), \"an area added after a clear counts\")\n"
        "    call BJassAssert(not IsPointInRegion(r, 15.0, 40.0), \"the cell that was not re-added stays clear\")\n"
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
    /* Read twice through the .tga: once to place the Barracks on the build grid (G_PlaceCreatedStructure, #684), once
     * for its footprint when it spawns. */
    T_EQ(asset_reads_tga, 2);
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

/* X Hero Siege parks its heroes for Player 9 (Player(8)) and tells players "Double click a hero to select him": a
 * Player(0) selection trigger (TriggerRegisterPlayerSelectionEventBJ) stores the hero on the first click and picks it when the same hero is selected again.
 * Here the event matched the selected unit's owner, so Player(0)'s trigger never fired for a Player 9 hero, and a
 * second click on the already-selected hero published nothing; nobody could pick a hero. */
TEST(wc3_custom_maps, double_click_picks_a_hero_another_player_owns) {
    gameClient_t *gc = &game.clients[0];
    edict_t *hero, *other;
    char hero_num[16], other_num[16];
    cstring_t click_hero[] = { "select", hero_num }, double_click_hero[] = { "select", hero_num, "sametype" };
    cstring_t click_other[] = { "select", other_num };

    setup_test_world();
    hero = alloc_test_unit(MAKEFOURCC('H','b','l','m'), 64.0f, 64.0f);
    other = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 256.0f, 64.0f);
    hero->s.player = other->s.player = 8;
    hero->svflags |= SVF_MONSTER; other->svflags |= SVF_MONSTER;
    hero->health.value = hero->health.max_value = other->health.value = other->health.max_value = 100.0f;
    gc->ps.number = 0;
    g_edicts[0].client = gc;
    snprintf(hero_num, sizeof(hero_num), "%u", hero->s.number);
    snprintf(other_num, sizeof(other_num), "%u", other->s.number);
    T_ASSERT(run_test_jass(
        "globals\n"
        "    unit chosen = null\n"
        "    integer selects = 0\n"
        "    integer picks = 0\n"
        "    integer owner_events = 0\n"
        "endglobals\n"
        "function OnSelect takes nothing returns nothing\n"
        "    call BJassAssert(GetTriggerPlayer() == Player(0), \"the selecting player triggers\")\n"
        "    call BJassAssert(GetOwningPlayer(GetTriggerUnit()) == Player(8), \"the selected hero is Player 9's\")\n"
        "    set selects = selects + 1\n"
        "    if chosen == GetTriggerUnit() then\n"
        "        set picks = picks + 1\n"
        "    endif\n"
        "    set chosen = GetTriggerUnit()\n"
        "endfunction\n"
        "function OnOwner takes nothing returns nothing\n"
        "    set owner_events = owner_events + 1\n"
        "endfunction\n"
        "function Verify takes integer s, integer p returns nothing\n"
        "    call BJassAssert(selects == s, \"selection events: \" + I2S(selects))\n"
        "    call BJassAssert(picks == p, \"picks: \" + I2S(picks))\n"
        "    call BJassAssert(owner_events == 0, \"the owner did not select anything\")\n"
        "endfunction\n"
        "function Verify1 takes nothing returns nothing\n"
        "    call Verify(1, 0)\n"
        "endfunction\n"
        "function Verify2 takes nothing returns nothing\n"
        "    call Verify(2, 1)\n"
        "endfunction\n"
        "function Verify3 takes nothing returns nothing\n"
        "    call Verify(3, 2)\n"
        "endfunction\n"
        "function Verify4 takes nothing returns nothing\n"
        "    call Verify(4, 2)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)\n"
        "    call TriggerAddAction(t, function OnSelect)\n"
        "    set t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(8), EVENT_PLAYER_UNIT_SELECTED, null)\n"
        "    call TriggerAddAction(t, function OnOwner)\n"
        "endfunction\n"));
    globals.ClientCommand(&g_edicts[0], 2, click_hero);
    G_RunEvents(); jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify1", true); jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    /* The second click of a double-click as a plain click, then as the client's same-type double-click. */
    globals.ClientCommand(&g_edicts[0], 2, click_hero);
    G_RunEvents(); jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify2", true); jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    globals.ClientCommand(&g_edicts[0], 3, double_click_hero);
    G_RunEvents(); jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify3", true); jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    /* Clicking another hero is a new selection, not a pick. */
    globals.ClientCommand(&g_edicts[0], 2, click_other);
    G_RunEvents(); jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify4", true); jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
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

/* 961 points of Lost Temple in 1.29.2 (blight-refused): a harvesting worker's pathing is closed exactly where walking
 * is, the amphibious one only where neither feet nor a hull pass. Both read open everywhere here. */
TEST(wc3_custom_maps, harvest_pathing_reads_as_walking_and_amphibious_as_walking_or_floating) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_PEONHARVESTPATHING), \"open to a worker\")\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY, false)\n"
        "    call BJassAssert(IsTerrainPathable(48, 48, PATHING_TYPE_PEONHARVESTPATHING), \"closed to a worker\")\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_FLOATABILITY, true)\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_AMPHIBIOUSPATHING), \"it swims here\")\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_FLOATABILITY, false)\n"
        "    call BJassAssert(IsTerrainPathable(48, 48, PATHING_TYPE_AMPHIBIOUSPATHING), \"neither walks nor swims\")\n"
        "    call SetTerrainPathable(48, 48, PATHING_TYPE_WALKABILITY, true)\n"
        "    call BJassAssert(not IsTerrainPathable(48, 48, PATHING_TYPE_AMPHIBIOUSPATHING), \"it walks here\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    setup_test_world();
}

/* Runs a script function that checks its globals with BJassAssert, and names the failed assertion. */
bool check_jass(cstring_t func) {
    jass_callbyname(level.vm, func, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", func, jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

/* Wintermaul DV 4 starts every level when the creep player's food used "becomes Less than or equal to 0"
 * (TriggerRegisterPlayerStateEvent; retail TriggerStrings.txt words the event "becomes"): two seconds in it kills a
 * placeholder unit that uses 10 food, and later the last creep of a wave dying or leaking does the same. The native
 * registered nothing, so no level ever started. Engine changes fire on a crossing in the frame scheduler.
 * GetTriggerPlayer and GetEventPlayerState name the change. */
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
    G_AddResource(G_GetPlayerByNumber(0), PLAYERSTATE_RESOURCE_GOLD, 600);
    globals.RunFrame();
    T_ASSERT(check_jass("Rich1"));
    G_AddResource(G_GetPlayerByNumber(0), PLAYERSTATE_RESOURCE_GOLD, 600);
    globals.RunFrame();
    T_ASSERT(check_jass("Rich1"));
    T_ASSERT(!jass_rterror_pending(level.vm));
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

/* Footmen Frenzy 9.0 declares the last team standing with CustomVictoryBJ, and its leave check then takes every player
 * of GetPlayersAll() whose slot is not playing out of the force. 1.29.2's RemovePlayer (0x4bfe20) makes the slot LEFT
 * only for a result other than victory, so the winners stay in. Here they left too: the force emptied, the next check
 * declared every team the winner, and the player whose barracks had fallen was shown "Victory!". */
TEST(wc3_custom_maps, a_winner_keeps_playing_so_the_leave_check_spares_it) {
    mapPlayer_t slots[4] = {
        { .used = true, .playerType = kPlayerTypeHuman },
        { .used = true, .playerType = kPlayerTypeComputer },
        { .used = true, .playerType = kPlayerTypeComputer },
        { .used = true, .playerType = kPlayerTypeComputer },
    };
    bool ok;

    setup_test_world();
    FOR_LOOP(i, 4) game.clients[i].mapplayer = slots + i;
    ok = run_test_jass(
        "globals\n"
        "    force all = CreateForce()\n"
        "endglobals\n"
        "function CheckIfPlayersLeave takes nothing returns nothing\n"
        "    if GetPlayerSlotState(GetEnumPlayer()) != PLAYER_SLOT_STATE_PLAYING then\n"
        "        call ForceRemovePlayer(all, GetEnumPlayer())\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    call ForceEnumPlayers(all, null)\n"
        "    call RemovePlayer(Player(0), PLAYER_GAME_RESULT_DEFEAT)\n"
        "    call RemovePlayer(Player(1), PLAYER_GAME_RESULT_VICTORY)\n"
        "    call RemovePlayer(Player(2), PLAYER_GAME_RESULT_TIE)\n"
        "    call BJassAssert(GetPlayerSlotState(Player(1)) == PLAYER_SLOT_STATE_PLAYING, \"the winner plays on\")\n"
        "    call BJassAssert(GetPlayerSlotState(Player(0)) == PLAYER_SLOT_STATE_LEFT, \"the defeated player left\")\n"
        "    call BJassAssert(GetPlayerSlotState(Player(2)) == PLAYER_SLOT_STATE_LEFT, \"a tie leaves too\")\n"
        "    call ForForce(all, function CheckIfPlayersLeave)\n"
        "    call BJassAssert(IsPlayerInForce(Player(1), all), \"the winner stays in the force\")\n"
        "    call BJassAssert(IsPlayerInForce(Player(3), all), \"so does a player still in the game\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(0), all), \"the defeated player is taken out\")\n"
        "endfunction\n");
    FOR_LOOP(i, 4) game.clients[i].mapplayer = NULL;
    T_ASSERT(ok);
}

#endif
