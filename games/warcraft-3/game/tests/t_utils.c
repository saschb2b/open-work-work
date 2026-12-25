/*
 * t_utils.c — Shared helpers for in-engine WC3 tests.
 *
 * Compiled once into the game module alongside the t_*.c files.
 * Provides alloc_test_unit(), reset_entities(), setup_test_world(),
 * and run_test_jass() for JASS integration tests.
 */
#ifdef BZ_TESTS

#include "../g_local.h"
#include "script/jass_ability_presentation.h"
#include "t_utils.h"
#include "../skills/s_channel_end.h"
#include "../skills/s_hit_clock.h"
#include "../skills/s_move_crowd.h"
#include "../player/player_machine.h"
#include "../player/shortcuts.h"
#include "../g_minimap_markers.h"
#include "../hud/card_order.h"
#include "../hud/chat_lines.h"
#include "../hud/hud_local.h"
#include "jass/jass.h"
#include "script/handle_ids.h"
#include "script/jass_item_text.h"
#include "units/hero_names.h"
#include <unistd.h> /* dup, dup2 */

extern jassModule_t jass_funcs[];
extern jassRawcode_t jass_rawcodes[];

static FILE *test_log_file; /* takes stderr between test_log_begin and test_log_end */
static int test_log_stderr = -1; /* the real stderr meanwhile */

bool test_log_begin(void) {
    fflush(stderr);
    test_log_file = tmpfile(), test_log_stderr = dup(STDERR_FILENO);
    /* dup2 returns the new descriptor on POSIX but 0 on Windows' CRT; -1 is the failure both agree on. Comparing
     * with STDERR_FILENO failed on Windows although stderr was redirected. */
    return test_log_file && test_log_stderr >= 0 && dup2(fileno(test_log_file), STDERR_FILENO) != -1;
}

cstring_t test_log_end(void) {
    static char text[1024];
    text[0] = '\0';
    fflush(stderr);
    if (test_log_stderr >= 0) dup2(test_log_stderr, STDERR_FILENO), close(test_log_stderr), test_log_stderr = -1;
    if (!test_log_file) return text;
    rewind(test_log_file);
    text[fread(text, 1, sizeof(text) - 1, test_log_file)] = '\0';
    fclose(test_log_file), test_log_file = NULL;
    return text;
}

void test_sound_event(edict_t *ent, uint32_t request, uint32_t event) {
    edict_t *player = g_edicts;
    player->client = game.clients;
    player->client->connected = true;
    player->client->ps.number = ent->s.player;
    char user[16], token[16], kind[16];
    snprintf(user, sizeof(user), "%u", ent->s.number);
    snprintf(token, sizeof(token), "%u", request);
    snprintf(kind, sizeof(kind), "%u", event);
    cstring_t args[] = {"sound_event", user, token, kind};
    G_ClientCommand(player, 4, args);
}

/* Start spell tests in a fresh world with a stationary caster and explicit resource pools. */
edict_t *make_hero(uint32_t class_id, float hp, float mana, float x, float y) {
	reset_entities();
	setup_test_world();
	edict_t *ent = alloc_test_unit(class_id, x, y);
	ent->health.value = hp;
	ent->health.max_value = hp;
	ent->mana.value = mana;
	ent->mana.max_value = mana;
	ent->svflags |= SVF_MONSTER;
	ent->stand = unit_stand;
	ent->movetype = MOVETYPE_NONE;
	unit_stand(ent);
	return ent;
}

edict_t *alloc_test_unit(uint32_t class_id, float x, float y) {
    static UnitWeapons_t const test_weapons = { .attacksEnabled = 3 };
    edict_t *ent = G_Spawn();
    ent->script_id = G_AllocJassObjectId(NULL);
    G_GiveGroupId(ent);
    G_InitUnitOrders(ent);
    G_InitUnitState(ent);
    ent->class_id = class_id;
    G_BindEntityData(ent);
    /* This helper constructs allocator-only units instead of running
     * SP_SpawnUnit. Give its generic movement fixture a permissive window;
     * focused PropWindow tests set their authored/runtime value explicitly. */
    ent->unitinfo.PropWindow = DEG2RAD(360.0f);
    /* Mirror the runtime structure classification installed by SP_SpawnUnit.
     * Tests exercising building behavior must not rely on authored type data
     * after the live unit has been allocated. */
    if (G_UnitIsBuilding(class_id)) {
        ent->s.flags |= EF_BUILDING;
        ent->aiflags |= AI_IMMOBILE;
        ent->runtime.flags |= UNIT_BALANCE_BUILDING;
        ent->movetype = MOVETYPE_NONE;
    }
    /* The fixture archive has no UnitWeapons.slk. Tests that construct attacks
     * by hand start with both authored weapon slots enabled unless they attach
     * a specific row for a disabled-slot case. */
    ent->data.UnitWeapons = &test_weapons;
    ent->s.origin2 = (vec2_t){x, y};
    ent->s.origin.x = x;
    ent->s.origin.y = y;
    ent->s.origin.z = 0;
    ent->bounds.min.x = x - 16;
    ent->bounds.min.y = y - 16;
    ent->bounds.max.x = x + 16;
    ent->bounds.max.y = y + 16;
    /* Match SP_SpawnUnit's liveness contract for real unit rows.  Order and
     * selection code uses health <= 0 as the authoritative dead predicate, so
     * a generic test unit must not silently start life as a corpse. */
    ent->health.max_value = MAX(ent->data.UnitBalance->maxHealth, 1.0f);
    ent->health.value = ent->health.max_value;
    ent->stand = unit_stand; /* every spawned unit has it, and each order that ends at once calls it (G_StandFromOrder) */
    return ent;
}

void reset_entities(void) {
    uint32_t cap = globals.max_edicts;
    G_ResetDeferredFrees();
    G_ResetHeroPassiveCaches();
    G_ResetCardOrder();
    G_ResetReviveSlots();
    S_MoveCrowdReset();
    G_ResetSelectionSoundState();
    G_ResetSoundPresentationState();
    G_CommandErrorReset();
    G_ResetAttackAlerts();
    G_MinimapMarkersReset();
    G_ResetUnitShortcutClicks();
    /* Pocket Factory's alloc-failure test shrinks max_edicts. Wipe only that range before restoring the limit.
     * The pool reset drops all actor skill overrides without reading ability rows a fixture may have released. */
    if (cap > MAX_ENTITIES) cap = MAX_ENTITIES;
    G_PoolsReset();
    memset(g_edicts, 0, sizeof(edict_t) * cap);
    /* Waypoints occupy a fixed edict ring. Reset its identity whenever the
     * fixture wipes the edict array so the next Waypoint_add reserves live
     * slots instead of reusing zeroed, non-inuse records. */
    memset(&level.waypoints, 0, sizeof(level.waypoints));
    /* AI towns outlive their halls, so the towns of the wiped world must not carry into the next fixture. */
    FOR_LOOP(i, MAX_PLAYERS) {
        if (level.bots[i].towns) gi.MemFree(level.bots[i].towns);
        level.bots[i].towns = NULL; ARRAY_COUNT(level.bots[i].towns) = 0;
    }
    globals.max_edicts = MAX_ENTITIES;
    globals.num_edicts = game.max_clients;
    globals.edicts = g_edicts;
    FOR_LOOP(i, game.max_clients) {
        g_edicts[i].s.number = i;
        g_edicts[i].client = &game.clients[i];
        game.clients[i].ps.number = i;
    }
    gi.ClearWorld();
}

/* CM_SetupTestPathmap is in routing.c, only compiled for test builds. */
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

/*
 * Minimal test world: an all-walkable pathmap covering coords up to 2048×2048
 * (64×64 cells at TILE_SIZE=32), and a valid MAPINFO so unit-data lookups,
 * area queries, and fog-of-war code don't crash on NULL pointers.
 */
#define TEST_PATHMAP_CELLS 64
static uint8_t test_pathmap_cells[TEST_PATHMAP_CELLS * TEST_PATHMAP_CELLS];
static mapInfo_t test_mapinfo;
static war3map_t test_worldmap;
static war3mapVertex_t test_vertices[(TEST_PATHMAP_CELLS + 1) * (TEST_PATHMAP_CELLS + 1)];

static uint32_t test_get_time(void) { return level.time; }
static void test_set_paused(bool paused) { (void)paused; }
/* Parallel shards share the per-user saves directory; game-module save slots
 * (hero_saveload_audit, JASS SaveGame) must stay private to this process. */
static void test_save_path(cstring_t rel, string_t out, uint32_t out_size) { strlcpy(out, Test_TempPath(rel), out_size); }
/* The server's own StoragePath, kept before the first reset replaces it, for a test of files in the private home
 * (tests/test_home.c) that EditStorage and VisitCatalog also reach (t_score_replay.c). */
__typeof__(gi.StoragePath) test_server_storage_path;
static bool test_save_path_storage(gameStorageKind_t kind, gameStorageAccess_t access,
                            cstring_t path, string_t out, uint32_t size) {
    if (kind != GAME_STORAGE_SAVE || access == GAME_STORAGE_PROBE || !out || !size) return false;
    test_save_path(path, out, size);
    return out[0] != '\0';
}


/* Pathmap tests need an explicit world-space transform; production maps normally provide it via war3map.w3e. */
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells) {
    CM_SetupTestPathmap(width, height, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0, 0}, .max = {(float)width, (float)height}));
}

void setup_test_world(void) {
    G_ClearGroundSurfaces();
	memset(&test_mapinfo, 0, sizeof(test_mapinfo));
	level.mapinfo = &test_mapinfo;
	G_InitPlayerAlliances(level.mapinfo);

	memset(&test_worldmap, 0, sizeof(test_worldmap));
	test_worldmap.width = TEST_PATHMAP_CELLS;
	test_worldmap.height = TEST_PATHMAP_CELLS;
	memset(test_vertices, 0, sizeof(test_vertices));
	for (int i = 0; i < (int)(sizeof(test_vertices) / sizeof(test_vertices[0])); i++)
		test_vertices[i].accurate_height = 0x2000;
	test_worldmap.vertices = test_vertices;
	world.map = &test_worldmap;

	memset(test_pathmap_cells, 0, sizeof(test_pathmap_cells));
	CM_SetupTestPathmap(TEST_PATHMAP_CELLS, TEST_PATHMAP_CELLS, test_pathmap_cells);
	CM_SetupTestWorldBounds(&MAKE(box2_t,
		.min = {-TEST_PATHMAP_CELLS * 16.0f, -TEST_PATHMAP_CELLS * 16.0f},
		.max = { TEST_PATHMAP_CELLS * 16.0f,  TEST_PATHMAP_CELLS * 16.0f}));
	G_BlightInit();

	/* Rebuild the area-node tree so spatial queries don't chase dangling entity
	 * links left over from previous tests. */
	gi.ClearWorld();

}

/* A computer plays slot `player`, as a map's load makes it of the player's type, with an AI script that does nothing. */
bool start_test_computer(uint32_t player) {
    game.clients[player].ps.number = player;
    game.clients[player].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    return G_BotStart(&game.clients[player].ps, "test_idle.ai", BOT_MELEE);
}

/* Every in-engine WC3 test starts from the state contract the old standalone harness provided. */
void reset_test_state(void) {
    G_TestResetScoreTransition();
    G_ResetDeferredFrees();
    /* Aura buffs are kept per edict slot and lifetime serial, and serials restart with each test's level: a unit in a
     * slot an earlier test's aura recipient used read that aura's buff (wc3_aura_buff_level.*). A map does this reset
     * in G_SpawnEntities. */
    G_ResetHeroPassiveCaches();
    G_ResetCardOrder();
    G_ResetReviveSlots();
    S_MoveCrowdReset();
    G_ResetClientViews(); /* a test's extra machine on a client would make the next test's client a shared seat */
    UI_ResetChatLines();
    /* A dialog test can clear the FDF templates between two Messaging tests.
     * Rebind on first use as UI_LoadHud does for a new map. A stale ChatDialog
     * pointer skipped binding and left ChatPlayerPopup without a menu. */
    memset(&hud.chat, 0, sizeof(hud.chat));
    UI_TestResetInfoPanelIconCache();
    /* The frame write list starts NULL and keeps the frames an earlier test wrote, stack frames included: a test that
     * built a frame without UI_WriteStart crashed when it ran alone and could match another test's dead pointer. */
    UI_ResetFrameWriteList();
    /* Which of the multiboard and the timer dialogs each client last got on top, cleared per map with the rest of hud:
     * a test that left a dialog over a board made the next test's first HUD write resend the board as well. */
    hud.timers_on_top_clients = 0;
    /* The game's animation cache keeps a filename per model index. A test that installs game_test_media.ModelIndex
     * hands out its own indices, so the cache kept names the server never registered there, and a later test's
     * model at that index got another model's sequences (wc3_doodad.spawn_enters_nonzero_stand_*, the
     * *_aura_custom_art_is_removed_* tests). Each test reloads what it registers, as G_SpawnEntities does per map. */
    G_FreeModels();
    G_ResetSelectionSoundState();
    G_ResetSoundPresentationState();
    G_CommandErrorReset();
    G_ResetAttackAlerts();
    /* Who has regenerated in this frame, by entity number, serial and time, which all start over with each test: the
     * Hero of wc3_paused_hero_regeneration missed 0.1 s after wc3_tranquility.timers_read_the_life_as_it_comes. */
    S_BeginFrameRegen();
    G_ClearJassNumbers();
    G_BotShutdown();
    if (level.vm) { jass_close(level.vm); level.vm = NULL; }
    S_TestChannelEnd = NULL;
    /* GetLocalPlayer's player: a test that set it made every later script run as that player's machine, so a
     * GetLocalPlayer() block ran for the wrong player (wc3_custom_maps.*local_player*, wc3_dialog.click_visibility*). */
    currentplayer = NULL;
    G_FowShutdown();
    G_BlightShutdown();
    globals.max_edicts = MAX_ENTITIES;
    memset(g_edicts, 0, sizeof(edict_t) * globals.max_edicts);
    globals.num_edicts = game.max_clients;
    globals.edicts = g_edicts;
    /* Restore player-slot client pointers so G_GetPlayerEntityByNumber works. */
    FOR_LOOP(i, game.max_clients) g_edicts[i].s.number = i;
    FOR_LOOP(i, game.max_clients) G_ClearPlayerAbilityAvailability(game.clients + i);
    memset(game.clients, 0, game.max_clients * sizeof(*game.clients));
    game.constants.dawnTimeGameHours = 6.0f;
    game.constants.duskTimeGameHours = 18.0f;
    game.constants.gameDayHours = 24.0f;
    game.constants.gameDayLength = 480.0f;
    /* MiscGame.txt's speed limits, so a test that changed one (the speed rune tests do) leaves no trace. */
    game.constants.minUnitSpeed = 150.0f;
    game.constants.maxUnitSpeed = game.constants.maxBldgSpeed = 400.0f;
    game.constants.minBldgSpeed = 25.0f;
    game.constants.foodCeiling = 100;
    game.constants.guardDistance = 600.0f;
    game.constants.maxGuardDistance = 1000.0f;
    game.constants.guardReturnMs = 5000;
    game.constants.upkeepUsageCount = 2;
    game.constants.upkeepGoldTaxCount = 3;
    game.constants.upkeepLumberTaxCount = 3;
    game.constants.upkeepUsage[0] = 50.0f;
    game.constants.upkeepUsage[1] = 80.0f;
    game.constants.upkeepGoldTax[0] = 0.0f;
    game.constants.upkeepGoldTax[1] = 0.30f;
    game.constants.upkeepGoldTax[2] = 0.60f;
    game.constants.upkeepLumberTax[0] = 0.0f;
    game.constants.upkeepLumberTax[1] = 0.0f;
    game.constants.upkeepLumberTax[2] = 0.0f;
    FOR_LOOP(i, game.max_clients) {
        game.clients[i].ps.number = i;
        game.clients[i].ps.stats[PLAYERSTATE_FOOD_CAP_CEILING] = 100;
        game.clients[i].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = 100;
        game.clients[i].ps.stats[PLAYERSTATE_LUMBER_UPKEEP_RATE] = 100;
        game.clients[i].jass.handicap = game.clients[i].jass.handicap_xp = 1.0f; /* G_InitMapPlayer's defaults */
        game.clients[i].jass.ai_difficulty = WC3_AI_DIFFICULTY_NORMAL;
        g_edicts[i].client = &game.clients[i];
    }
    G_ClearJassGroupRegistry();
    G_ClearAbilityPresentationOverrides();
    G_ClearJassFrames();
    G_ClearItemTextOverrides();
    G_ClearHeroNames();
    G_ClearRegionRegistry();
    G_ClearLeaderboardRegistry();
    G_ClearTerrainPathEdits();
    G_ClearScriptImages();
    G_ClearMultiboardRegistry();
    memset(&level, 0, sizeof(level));
    FOR_LOOP(i, MAX_PLAYERS) level.player_leaderboards[i] = -1;
    strlcpy(level.map_path, "Maps\\Campaign\\SaveTest.w3m", sizeof(level.map_path));
    memset(&test_mapinfo, 0, sizeof(test_mapinfo));
    level.mapinfo = &test_mapinfo;
    G_InitPlayerAlliances(level.mapinfo);
    gi.GetTime = test_get_time;
    gi.SetPaused = test_set_paused;
    if (!test_server_storage_path) test_server_storage_path = gi.StoragePath;
    gi.StoragePath = test_save_path_storage;
    /* No pathing map, as the process starts: a test's small map (wc3_pathfinding's 10x10) walled in every unit a
     * later test moved outside it. */
    CM_SetupTestPathmap(0, 0, NULL);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0, 0}, .max = {512, 384}));
    gi.ClearWorld();
}

static void ignore_jass_error(cstring_t message) { (void)message; }

/*
 * run_test_jass — load a synthetic JASS map script and run its main().
 *
 * Initializes a fresh JASS VM, loads Scripts\common.j and Scripts\Blizzard.j
 * from the test fixture MPQ, evaluates the given source, calls main(), and
 * pumps all coroutines.  The VM is stored in level.vm so callers can inspect
 * C-level game state (level.quests, level.events) after the call returns.
 * The VM is closed automatically by reset_test_state() before the next test.
 *
 * Returns true if loading and running both succeed. The test host captures VM
 * errors so callers can distinguish expected failures from test failures.
 */
static bool run_test_jass_impl(cstring_t src, cstring_t expected, bool reforged) {
    /* jass_dobuffer mutates the string in-place; duplicate to avoid clobbering read-only literals. */
    uint32_t len = strlen(src);
    string_t buf = gi.MemAlloc(len + 1);
    memcpy(buf, src, len + 1);

    /* A test may run more than one script. The triggers of the one before go with its program, so its events go too:
     * a second script of wc3_site_cancel ran the first one's freed actions. */
    if (level.vm) {
        G_ClearJassNumbers(); jass_close(level.vm); level.vm = NULL;
        G_FreeEventQueue(); memset(&level.events, 0, sizeof(level.events));
    }

    jass_sethost(&MAKE(jassHost_t,
        .MemAlloc         = gi.MemAlloc,
        .MemFree          = gi.MemFree,
        .GetTime          = gi.GetTime,
        .ReadFile         = Game_ReadFile,
        .natives          = jass_funcs,
        .rawcodes         = jass_rawcodes,
        .GetPlayerByNumber = G_GetLanePlayer,
        .PlayerHasMachine = G_PlayerHasMachine,
        .TimerCoroutineValid = G_TimerCoroutineValid,
        .RuntimeError     = ignore_jass_error,
        .SaveHandle       = G_SaveJassHandle,
        .LoadHandle       = G_LoadJassHandle,
        .HandleId         = G_JassHandleId,
        .Numbers          = &jass_numbers,
        .IsZeroHandle     = G_JassIsZeroHandle,
        .HandleSerial     = G_JassHandleSerial,
        .VariableChanged  = G_JassVariableChanged,
    ));
    level.vm = jass_newstate();

    jass_dofile(level.vm, "Scripts\\common.j");
    /* G_SpawnEntities' order: the shared Reforged declarations add only what the data set's scripts lack. */
    bool const loaded = !reforged || jass_dofile_ex(level.vm, "Scripts\\common.txt", JASS_MODE_JASS_MISSING);
    jass_dofile(level.vm, "Scripts\\Blizzard.j");
    if (!loaded || (reforged && !jass_dofile_ex(level.vm, "Scripts\\ReforgedBlizzard.j", JASS_MODE_JASS_MISSING))) {
        fprintf(stderr, "JASS test error: share/Scripts Reforged declarations did not load\n");
        gi.MemFree(buf);
        return false;
    }
    bool const ready = jass_dobuffer_ex(level.vm, buf, JASS_MODE_CHECK_NAMES);
    gi.MemFree(buf);

    if (ready) {
        jass_callbyname(level.vm, "main", true);
        jass_runevents(level.vm);
    }

    if (expected)
        return jass_rterror_pending(level.vm) && !strcmp(jass_rterror_message(level.vm), expected);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
    return false;
}

bool run_test_jass(cstring_t src) { return run_test_jass_impl(src, NULL, false); }
bool run_test_jass_error(cstring_t src, cstring_t expected) { return run_test_jass_impl(src, expected, false); }
bool run_test_jass_reforged(cstring_t src) { return run_test_jass_impl(src, NULL, true); }

/* Engine-side map launch tests (games/warcraft-3/tests/test_map_launch.c) run
 * SV_Map and read one player of the loaded match here. Returns false unless
 * main() has run without a JASS runtime error, such as a failed BJassAssert. */
bool G_TestLaunchedPlayer(uint32_t number, uint32_t *controller, bool *melee_ai) {
    gameClient_t const *client;

    if (number >= MAX_PLAYERS || !level.vm || !level.scriptsConfigured || !level.scriptsStarted ||
        jass_rterror_pending(level.vm)) {
        return false;
    }
    client = G_GetPlayerClientByNumber(number);
    if (client->ps.number != number) return false;
    *controller = client->jass.controller;
    *melee_ai = level.bots[number].vm && level.bots[number].mode == BOT_MELEE;
    return true;
}

/* Engine-side map launch tests read the units a map placed: how many of a type are in play, and the hit points of the
 * last of them. */
uint32_t G_TestUnits(uint32_t class_id, float *health, float *max) {
    uint32_t n = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t const *e = &g_edicts[i];
        if (!e->inuse || e->class_id != class_id) continue;
        *health = e->health.value, *max = e->health.max_value, n++;
    }
    return n;
}

/* An upgrade as the loaded map plays it (process_map_launch.objects*): its levels, a level's gold and name. False
 * when the game has no such upgrade. */
bool G_TestUpgrade(uint32_t id, int32_t at, int32_t *levels, int32_t *gold, cstring_t *name) {
    char code[5] = { 0 };
    memcpy(code, &id, 4);
    cstring_t const names = FindConfigValue(code, "Name");
    if (G_UpgradeData(id)->id != id) return false;
    *levels = G_UpgradeData(id)->maxLevel, *gold = G_UpgradeGoldCost(id, at);
    *name = names ? G_StringForLevel(names, (uint32_t)at) : "";
    return true;
}

/* The owner and resources of the first spawned entity of a class, for the launch tests of placed units
 * (test_map_launch.c); false when the launched map spawned none. */
bool G_TestPlacedUnit(uint32_t class_id, uint32_t *owner, uint32_t *resources) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) {
        *owner = ent->s.player, *resources = ent->resources;
        return true;
    }
    return false;
}

/* The gold of one player of the loaded match, for the launch of a map whose script the map editor changed
 * (process_map_launch.script*): false unless main() has run without a JASS runtime error. */
bool G_TestLaunchedGold(uint32_t number, uint32_t *gold) {
    uint32_t controller;
    bool melee_ai;
    if (!G_TestLaunchedPlayer(number, &controller, &melee_ai)) return false;
    *gold = G_GetPlayerClientByNumber(number)->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    return true;
}

/* The launched player's lobby choices as its natives answer them: GetPlayerHandicap's multiplier and the
 * GetAIDifficulty / MeleeDifficulty level (wc3_api and wc3_bot cover the natives over these fields). */
bool G_TestLaunchedPlayerSlot(uint32_t number, float *handicap, uint32_t *difficulty) {
    if (number >= MAX_PLAYERS || !level.vm || jass_rterror_pending(level.vm)) return false;
    *handicap = G_GetPlayerClientByNumber(number)->jass.handicap;
    *difficulty = G_GetPlayerClientByNumber(number)->jass.ai_difficulty;
    return true;
}

/* The colour a launched player's units take (G_PlayerTeamColor): the lobby slot's pick, else the player's number as
 * SV_ApplyLobbySettings defaults it. */
bool G_TestLaunchedColor(uint32_t number, uint32_t *color) {
    if (number >= MAX_PLAYERS || !level.vm || jass_rterror_pending(level.vm)) return false;
    *color = G_PlayerTeamColor(number);
    return true;
}

__attribute__((constructor)) static void register_test_reset(void) { Test_SetBeforeEach(reset_test_state); }


#endif /* BZ_TESTS */
