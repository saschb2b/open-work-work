/*
 * test_map_launch.c — whole-map launches through SV_Map in the engine binary.
 *
 * Each launch runs the real lobby resolver (SV_ApplyLobbySettings), the map's
 * config() and main(). The fixture maps come from tools/wc3fixturegen.py: W3I
 * players 0-3 are User slots, player 4 is Neutral, and config() sets User for
 * players 0-3 and Creep for player 4. main() asserts each player's controller
 * and slot state with BJassAssert and then runs MeleeStartingAI.
 *
 * The process_ suite prefix keeps these out of `*` runs: a launch replaces the
 * game state the in-engine wc3_* tests share. `make test-wc3-map-launch` runs
 * each launch in its own process.
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"
#include "common/mapinfo.h"

bool G_TestLaunchedPlayer(uint32_t number, uint32_t *controller, bool *melee_ai);
uint32_t G_TestUnits(uint32_t class_id, float *health, float *max);
bool G_TestPlacedUnit(uint32_t class_id, uint32_t *owner, uint32_t *resources);
bool G_TestLaunchedGold(uint32_t number, uint32_t *gold);
bool G_TestUpgrade(uint32_t id, int32_t at, int32_t *levels, int32_t *gold, cstring_t *name);
void G_TestGameplayConstants(cstring_t key, float *decay, cstring_t *skin);
bool G_TestAbility(uint32_t id, uint32_t at, int32_t *levels, float *data_a, float *cost, uint32_t *code);
bool G_TestLaunchedPlayerSlot(uint32_t number, float *handicap, uint32_t *difficulty);
bool G_TestLaunchedRace(uint32_t number, uint32_t *race, uint32_t *shown, bool *random);
bool G_TestLaunchedColor(uint32_t number, uint32_t *color);

enum { LAUNCH_USER = 0, LAUNCH_COMPUTER = 1, LAUNCH_CREEP = 4, LAUNCH_NONE = 5 };

static void expect_launched_player(uint32_t number, uint32_t controller, bool melee_ai) {
    uint32_t actual_controller = ~0u;
    bool actual_ai = !melee_ai;

    T_ASSERT(G_TestLaunchedPlayer(number, &actual_controller, &actual_ai));
    T_EQ(actual_controller, controller);
    T_EQ(actual_ai, melee_ai);
}

static void expect_launched_slot(uint32_t number, float handicap, uint32_t difficulty) {
    float actual_handicap = 0.0f;
    uint32_t actual_difficulty = ~0u;

    T_ASSERT(G_TestLaunchedPlayerSlot(number, &actual_handicap, &actual_difficulty));
    T_FEQ(actual_handicap, handicap, 0.0001f);
    T_EQ(actual_difficulty, difficulty);
}

static void expect_launched_color(uint32_t number, uint32_t color) {
    uint32_t actual = ~0u;

    T_ASSERT(G_TestLaunchedColor(number, &actual));
    T_EQ(actual, color);
}

static lobbyState_t launch_lobby_echo;
static void capture_lobby_echo(lobbyState_t const *state) { launch_lobby_echo = *state; }

TEST(process_map_launch, lobby_slots_reach_main_and_only_computer_starts_ai) {
    cstring_t map = "Maps/Launch-lobby.w3m";
    static client_t host; /* a netchan holds whole message buffers: off the stack */
    struct client_static old_cls = cls;
    void (*old_update)(lobbyState_t const *) = menu.UpdateLobbySetup;

    /* A single-player custom game goes through the local lobby; these are the lines Custom Game's Start publishes
     * after picking Computer (Insane) and 70% for the second slot (menu_fdf.custom_game_slot_difficulty_and_handicap). */
    T_ASSERT(SV_StartLocalLobby(map));
    T_EQ(sv.state, ss_lobby);
    Cmd_ExecuteString("lobby_config 2 4 Launch");
    Cmd_ExecuteString("lobby_slot 0 1 0 1 1 0 0 1 100 \"Host\"");
    Cmd_ExecuteString("lobby_slot 1 1 1 2 1 0 1 2 70 \"Computer (Insane)\"");
    Cmd_ExecuteString("lobby_slot 2 1 2 3 1 0 2 1 100 \"Closed\"");
    Cmd_ExecuteString("lobby_slot 3 1 3 0 1 0 3 1 100 \"Open\"");
    /* The dedicated host is the occupied Human slot; Open stays unoccupied. */
    T_ASSERT(svs.lobby.slots[0].occupied);
    T_ASSERT(!svs.lobby.slots[3].occupied);

    /* What a LAN guest's setup screen receives: svc_lobby_setup through the client's own parser. */
    host.state = cs_connected;
    host.lobby_slot = 0;
    SZ_Init(&host.netchan.message, host.netchan.message_buf, MAX_MSGLEN);
    svs.lobby.starting = true, svs.lobby.countdown = 4; /* mid start countdown: the bytes before the slot table */
    SV_LobbyWriteSetup(&host);
    svs.lobby.starting = false, svs.lobby.countdown = 0;
    cls.state = ca_connected;
    cls.netchan.remote_address.type = NA_LOOPBACK; /* the map is local: no transfer */
    menu.UpdateLobbySetup = capture_lobby_echo;
    CL_ParseServerMessage(&host.netchan.message);
    menu.UpdateLobbySetup = old_update;
    cls = old_cls;
    T_ASSERT(launch_lobby_echo.starting);
    T_EQ(launch_lobby_echo.countdown, 4); /* read once: a count read twice shifted the slot table a byte */
    T_EQ(launch_lobby_echo.slot_count, 4);
    T_EQ(launch_lobby_echo.slots[1].type, LOBBY_SLOT_COMPUTER);
    T_EQ(launch_lobby_echo.slots[1].difficulty, 2);
    T_EQ(launch_lobby_echo.slots[1].handicap, 70);
    T_EQ(launch_lobby_echo.slots[0].difficulty, 1);
    T_EQ(launch_lobby_echo.slots[0].handicap, 100);

    SV_Map(map);

    T_EQ(sv.state, ss_game);
    expect_launched_player(0, LAUNCH_USER, false);
    expect_launched_player(1, LAUNCH_COMPUTER, true);
    expect_launched_player(2, LAUNCH_NONE, false);
    expect_launched_player(3, LAUNCH_NONE, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
    expect_launched_slot(0, 1.0f, 1);
    expect_launched_slot(1, 0.7f, 2); /* AI_DIFFICULTY_INSANE */
    expect_launched_slot(4, 1.0f, 1); /* no slot: the defaults */
}

/* A lobby slot left at Random (race 0, the setup screen's default) plays one of the four races: GetPlayerRace answers
 * it, so a melee map's MeleeStartingUnits builds that race's base. Its loading screen still shows Random and
 * IsPlayerRacePrefSet(RACE_PREF_RANDOM) still holds. A chosen race stays as chosen, an empty slot gets none. */
TEST(process_map_launch, random_race_becomes_a_race_at_start) {
    cstring_t map = "Maps/Launch-lobby.w3m";
    uint32_t race, shown;
    bool random;

    T_ASSERT(SV_StartLocalLobby(map));
    Cmd_ExecuteString("lobby_config 2 4 Launch");
    Cmd_ExecuteString("lobby_slot 0 1 0 1 0 0 0 1 100 \"Host\"");
    Cmd_ExecuteString("lobby_slot 1 1 1 2 2 0 1 1 100 \"Computer (Normal)\"");
    Cmd_ExecuteString("lobby_slot 2 1 2 3 0 0 2 1 100 \"Closed\"");
    Cmd_ExecuteString("lobby_slot 3 1 3 0 0 0 3 1 100 \"Open\"");
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestLaunchedRace(0, &race, &shown, &random));
    T_ASSERT(race >= kPlayerRaceHuman && race <= kPlayerRaceNightElf);
    T_EQ(shown, kPlayerRaceNone);
    T_ASSERT(random);
    T_ASSERT(G_TestLaunchedRace(1, &race, &shown, &random));
    T_EQ(race, kPlayerRaceOrc);
    T_ASSERT(!random);
    T_ASSERT(G_TestLaunchedRace(2, &race, &shown, &random));
    T_EQ(race, kPlayerRaceNone);
}

TEST(process_map_launch, adjustable_seats_one_computer_in_main) {
    T_ASSERT(!svs.lobby.active);
    SV_Map("Maps/Launch-adjustable.w3m");
    T_EQ(sv.state, ss_game);
    expect_launched_player(0, LAUNCH_USER, false);
    expect_launched_player(1, LAUNCH_COMPUTER, true);
    expect_launched_slot(1, 1.0f, 1);
    expect_launched_player(2, LAUNCH_USER, false);
    expect_launched_player(3, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
}

TEST(process_map_launch, direct_launch_keeps_config_controllers_in_main) {
    cstring_t map = "Maps/Launch-direct.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    for (uint32_t i = 0; i < 4; i++) expect_launched_slot(i, 1.0f, 1); /* no lobby: 100% and Normal */
    expect_launched_player(4, LAUNCH_CREEP, false);
    /* No lobby: each player keeps the colour of its number. This classic map's Neutral Hostile (its slot 12) is the
     * engine's player 24 and takes TeamColor24, 1.29's neutral colour; TeamColor12 is maroon there. */
    for (uint32_t i = 0; i < 4; i++) expect_launched_color(i, i);
    expect_launched_color(PLAYER_NEUTRAL_AGGRESSIVE, 24);
}

/* Launch-saved is Launch-direct read and written again through the map-file codecs (maptool -roundtrip -save at
 * fixture time, docs/editor.md): the saved archive plays exactly as the original. */
TEST(process_map_launch, saved_map_plays_like_the_direct_launch) {
    cstring_t map = "Maps/Launch-saved.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
}

/* Launch-props is Launch-direct with its name, loading screen title and camera margins changed as the editor's Map
 * Properties dialog changes them (maptool -props -set -margins -save at fixture time, docs/editor/map-properties.md):
 * the playable area and camera bounds follow the margins, and the map plays as the original. */
TEST(process_map_launch, props_map_plays_like_the_direct_launch) {
    cstring_t map = "Maps/Launch-props.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
}

/* Launch-resized is Launch-direct with 32 tiles more at its left and a left camera margin of 6, as the editor's Map
 * Size page with Modify Map Bounds resizes it (maptool -props -resize -margins -save at fixture time,
 * docs/editor/map-size.md): 64 by 32 tiles with its pathing built for them, and the map plays as the original. */
TEST(process_map_launch, resized_map_plays_like_the_direct_launch) {
    cstring_t map = "Maps/Launch-resized.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
}

/* Launch-scenario is a two-player map given a third, Computer player, one force with allied victory and Footman
 * unavailable to every player as the editor's Scenario dialog gives them (maptool -scenario -player -force
 * -unavailable -save at fixture time, docs/editor/scenario.md), war3map.j's World Editor parts rewritten from
 * war3map.w3i: main asserts the alliances, the allied victory and the tech limit, and the Computer starts its AI. */
TEST(process_map_launch, scenario_map_plays_its_new_player_forces_and_techtree) {
    cstring_t map = "Maps/Launch-scenario.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    expect_launched_player(0, LAUNCH_USER, false);
    expect_launched_player(1, LAUNCH_USER, false);
    expect_launched_player(2, LAUNCH_COMPUTER, true);
}

/* Launch-misc is Launch-direct given a decay time and a gold icon of its own as the editor's Gameplay Constants and
 * Game Interface dialogs give them (maptool -misc -set -save at fixture time with the editor data's metadata,
 * docs/editor/gameplay-constants.md): the game runs with the map's war3mapMisc.txt value, not the fixture table's,
 * holds the map's war3mapSkin.txt, and the map plays as the original. */
TEST(process_map_launch, misc_map_plays_with_its_gameplay_constants_and_interface) {
    float decay = 0;
    cstring_t icon = NULL;

    T_ASSERT(!svs.lobby.active);
    SV_Map("Maps/Launch-direct.w3m");
    T_EQ(sv.state, ss_game);
    G_TestGameplayConstants("GoldIcon", &decay, &icon);
    T_ASSERT(decay != 123.5f && !icon);

    SV_Map("Maps/Launch-misc.w3m");
    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    G_TestGameplayConstants("GoldIcon", &decay, &icon);
    T_ASSERT(decay == 123.5f);
    T_STREQ(icon ? icon : "", "UI\\Test\\Gold.blp");
}

/* Launch-objects is Launch-direct with object data the editor's Object Editor writes and two units the Unit palette
 * places (maptool -objects -obj -new -place -save at fixture time with the editor data's metadata,
 * docs/editor/object-editor.md): with the map's own placements loaded, the Footman has the hit points the map gives
 * it and the custom Footman h000 its own. */
TEST(process_map_launch, objects_map_plays_its_custom_units) {
    cstring_t map = "Maps/Launch-objects.w3m";
    float health = 0, max = 0;

    T_ASSERT(!svs.lobby.active);
    Cvar_Set("wc3_load_units_from_map_data", "1");
    SV_Map(map);
    Cvar_Set("wc3_load_units_from_map_data", "0");

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    T_EQ(G_TestUnits(MAKEFOURCC('h', 'f', 'o', 'o'), &health, &max), 1u);
    T_ASSERT(max == 777 && health == 777);
    T_EQ(G_TestUnits(MAKEFOURCC('h', '0', '0', '0'), &health, &max), 1u);
    T_ASSERT(max == 555 && health == 555);
    /* war3map.w3q: the custom upgrade R000 of Rhme (3 levels, 100 gold and 75 more a level in the fixture table) has
     * the map's five levels, 110 gold and 30 more a level, and the names the map gives its first and fourth level. */
    int32_t levels = 0, gold = 0;
    cstring_t name = NULL;
    T_ASSERT(G_TestUpgrade(MAKEFOURCC('R', '0', '0', '0'), 4, &levels, &gold, &name));
    T_ASSERT(levels == 5 && gold == 200);
    T_STREQ(name, "Vierte");
    T_ASSERT(G_TestUpgrade(MAKEFOURCC('R', '0', '0', '0'), 1, &levels, &gold, &name));
    T_ASSERT(gold == 110);
    T_STREQ(name, "Erste");
    T_ASSERT(G_TestUpgrade(MAKEFOURCC('R', 'h', 'm', 'e'), 2, &levels, &gold, &name) && levels == 3 && gold == 175);
    /* war3map.w3a: the custom ability A000 of Holy Light has the map's five levels and at the fifth the map's Data A
     * and mana cost; like 1.29.2 (#2825), its unedited second level inherits stock AHhb (0 in the fixture SLK), not
     * the map's edit to original AHhb (123). */
    uint32_t const a000 = MAKEFOURCC('A', '0', '0', '0'), ahhb = MAKEFOURCC('A', 'H', 'h', 'b');
    float heal = 0, mana = 0;
    uint32_t code = 0;
    T_ASSERT(G_TestAbility(a000, 5, &levels, &heal, &mana, &code));
    T_ASSERT(levels == 5 && heal == 777 && mana == 20 && code == ahhb);
    T_ASSERT(G_TestAbility(a000, 2, &levels, &heal, &mana, &code) && heal == 0);
    T_ASSERT(G_TestAbility(ahhb, 2, &levels, &heal, &mana, &code) && heal == 123 && levels != 5);
}

/* Launch-regions is Launch-direct with a region and a camera added as the editor's Region and Camera palettes add
 * them (maptool -add -save at fixture time, docs/editor/regions-and-cameras.md): the map with its war3map.w3r, which
 * the game leaves to the script as 1.29.2 does (docs/games/warcraft-3/weather.md), plays as the original. */
TEST(process_map_launch, regions_map_plays_like_the_direct_launch) {
    cstring_t map = "Maps/Launch-regions.w3m";

    T_ASSERT(!svs.lobby.active);
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
}

/* A footman and a gold mine as World Editor places them (wc3fixturegen.py placed): player 0's and Neutral Passive's
 * (27 in the map's 1.29 numbering), the mine with 12500 gold. The map's script creates no units, so the launch spawns
 * them from war3mapUnits.doo (wc3_load_units_from_map_data 1, which a World Editor map, whose script creates its
 * units, does without). */
static void expect_placed(cstring_t map, uint32_t footman, uint32_t gold) {
    uint32_t owner = ~0u, resources = ~0u;

    Cvar_Set("wc3_load_units_from_map_data", "1");
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestPlacedUnit(MAKEFOURCC('h', 'f', 'o', 'o'), &owner, &resources));
    T_EQ(owner, footman);
    T_ASSERT(G_TestPlacedUnit(MAKEFOURCC('n', 'g', 'o', 'l'), &owner, &resources));
    T_EQ(owner, PLAYER_NEUTRAL_PASSIVE);
    T_EQ(resources, gold);
}

TEST(process_map_launch, placed_units_spawn_with_their_owner_and_gold) {
    expect_placed("Maps/Launch-placed.w3m", 0, 12500);
}

/* Launch-units is Launch-placed with the footman given to player 1 and the mine 7777 gold as the editor's Unit
 * Properties dialog writes them (maptool -units -set -save at fixture time, docs/editor/object-properties.md). */
TEST(process_map_launch, units_changed_in_their_properties_play_with_the_change) {
    expect_placed("Maps/Launch-units.w3m", 1, 7777);
}

/* Launch-script is Launch-direct with a timer trigger typed into its war3map.j, checked and saved as the map editor
 * saves it (maptool -script -save at fixture time; test_editor_script.c types the same and saves the same bytes,
 * docs/editor/script.md). The edited script still runs main() as before, and its trigger fires in the game: half a
 * second in, player 1 has the trigger's 3217 gold, which nothing else gives. */
TEST(process_map_launch, script_edited_map_runs_its_trigger) {
    uint32_t gold = 0;

    T_ASSERT(!svs.lobby.active);
    SV_Map("Maps/Launch-script.w3m");

    T_EQ(sv.state, ss_game);
    for (uint32_t i = 0; i < 4; i++) expect_launched_player(i, LAUNCH_USER, false);
    expect_launched_player(4, LAUNCH_CREEP, false);
    T_ASSERT(G_TestLaunchedGold(0, &gold));
    T_NE(gold, 3217);
    for (uint32_t i = 0; i < 10; i++) SV_Frame(FRAMETIME);
    T_ASSERT(G_TestLaunchedGold(0, &gold));
    T_EQ(gold, 3217);
}

/* Launch-newmap is the map the editor's File > New Map makes from the editor's fixture data, in each edition's format
 * (maptool -newmap -save at fixture time, docs/editor/new-map.md): one user player, nothing placed, and no script,
 * so the script test_editor_newmap.c pastes into it is put in by maptool -script -j. Its config() sets up player 1
 * and its main() asserts it, so the player's state proves both ran. */
static void expect_new_map_plays(cstring_t map) {
    T_ASSERT(!svs.lobby.active);
    SV_Map(map);
    T_EQ(sv.state, ss_game);
    expect_launched_player(0, LAUNCH_USER, false);
}

TEST(process_map_launch, newmap_roc_plays) { expect_new_map_plays("Maps/Launch-newmap.w3m"); }
TEST(process_map_launch, newmap_tft_plays) { expect_new_map_plays("Maps/Launch-newmap.w3x"); }
