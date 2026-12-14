#ifdef BZ_TESTS
/*
 * t_lobby_options.c — a lobby's Advanced Options at the start of a map (issue #555), as 1.29.2 plays them
 * (docs/games/warcraft-3/lobby-options.md). The lobby's options word seeds the map flags before config(), and
 * G_RunMapConfig applies the lobby's teams, its start locations and the starting visibility after it. The menu's
 * side is games/warcraft-3/tests/test_menu_advanced_options.c, the whole launch test_map_launch_options.c.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/game_options.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define LO_PLAYERS 4 // map players the tests seat, on start locations 0-3
#define LO_TEAM_ALLIANCES 63u // alliance bits 0-5, what 1.29.2 gives lobby teammates (measured)
#define LO_RUNS 16 // launches a random placement is drawn in; enough to see it is not the map's own

/* config() as World Editor writes it for a 4-player melee map: every player in team 0 (InitCustomTeams), each on its
 * own start location, Teams Together placement, and locations 0/1 and 2/3 each other's high-priority neighbours. */
static char const lo_config[] =
    "function config takes nothing returns nothing\n"
    "  local integer i = 0\n"
    "  call SetPlayers(4)\n"
    "  call SetTeams(4)\n"
    "  call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)\n"
    "  loop\n"
    "    exitwhen i == 4\n"
    "    call SetPlayerTeam(Player(i), 0)\n"
    "    call SetPlayerStartLocation(Player(i), i)\n"
    "    call SetStartLocPrioCount(i, 1)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  call SetStartLocPrio(0, 0, 1, MAP_LOC_PRIO_HIGH)\n"
    "  call SetStartLocPrio(1, 0, 0, MAP_LOC_PRIO_HIGH)\n"
    "  call SetStartLocPrio(2, 0, 3, MAP_LOC_PRIO_HIGH)\n"
    "  call SetStartLocPrio(3, 0, 2, MAP_LOC_PRIO_HIGH)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static mapTeam_t lo_teams[2];
static bool lo_fog; /* lo_launch sizes the fog grid, as G_SpawnEntities does before config() */

/* Seats LO_PLAYERS lobby humans on a melee map in the lobby teams {0,1} and {2,3} (seated: the lobby resolved them),
 * starts the map flags with `options` and runs config() through G_RunMapConfig, the production path. */
static void lo_launch(uint32_t options, bool seated, cstring_t config) {
    static char config_marker[] = "function config takes nothing returns nothing\n";
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    /* What G_SpawnEntities' memset of level clears and the per-test reset only clears once: a test may launch twice. */
    level.scriptsConfigured = false;
    memset(&level.setup, 0, sizeof(level.setup));
    if (lo_fog) G_FowInit();
    info = (mapInfo_t *)level.mapinfo;
    info->flags = melee_map;
    info->lobbyOptions = options;
    lo_teams[0] = (mapTeam_t){ .playerMasks = 0x3 };
    lo_teams[1] = (mapTeam_t){ .playerMasks = 0xC };
    info->teams = lo_teams, info->num_teams = 2;
    FOR_LOOP(i, LO_PLAYERS) {
        info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = seated,
                                          .startingPosition = { 100.0f + 100.0f * i, 100.0f } };
        game.clients[i].mapplayer = &info->players[i];
        game.clients[i].connected = true;
        /* the per-test reset clears these; a test that launches twice clears them for its second launch */
        game.clients[i].ps.team = 0, game.clients[i].ps.start_location = 0, game.clients[i].ps.rdflags = 0;
    }
    G_GameOptionsInitMap(info);
    T_ASSERT(run_test_jass(config ? config : lo_config));
    info->mapscript = config_marker;
    G_RunMapConfig();
    T_ASSERT(level.scriptsConfigured);
    info->mapscript = NULL;
}

static void lo_end(void) {
    FOR_LOOP(i, LO_PLAYERS) game.clients[i].mapplayer = NULL;
    ((mapInfo_t *)level.mapinfo)->teams = NULL, ((mapInfo_t *)level.mapinfo)->num_teams = 0;
}

static int32_t lo_start(uint32_t player) { return game.clients[player].ps.start_location; }

/* The launched map's flags, for the map launch test of `lobby_options` (test_map_launch_options.c). False unless
 * main() ran without a JASS runtime error. */
bool G_TestLaunchedMapFlags(uint32_t *flags) {
    if (!level.vm || !level.scriptsStarted || jass_rterror_pending(level.vm)) return false;
    *flags = level.setup.map_flags;
    return true;
}

/* IsMapFlagSet answers the host's options from the first line of config() on: Blizzard.j's melee start reads
 * MAP_RANDOM_HERO itself. A direct +map has no lobby and starts with none. */
TEST(wc3_lobby_options, map_flags_start_with_the_lobby_options) {
    lo_launch(WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_RANDOM_HERO, true,
              "function config takes nothing returns nothing\n"
              "  call BJassAssert(IsMapFlagSet(MAP_RANDOM_HERO), \"random hero\")\n"
              "  call BJassAssert(IsMapFlagSet(MAP_LOCK_ALLIANCE_CHANGES), \"lock teams\")\n"
              "  call BJassAssert(IsMapFlagSet(MAP_RESOURCE_TRADING_ALLIES_ONLY), \"lock teams trading\")\n"
              "  call BJassAssert(not IsMapFlagSet(MAP_RANDOM_RACES), \"random races\")\n"
              "  call BJassAssert(not IsMapFlagSet(MAP_FOG_ALWAYS_VISIBLE), \"visibility\")\n"
              "endfunction\n"
              "function main takes nothing returns nothing\n"
              "endfunction\n");
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(level.setup.map_flags, WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_RANDOM_HERO);
    G_GameOptionsInitMap(NULL);
    T_EQ(level.setup.map_flags, 0u);
    lo_end();
}

/* config() put every player in team 0; the lobby's teams stand after it, and teammates ally each other both ways with
 * alliance bits 0-5 and never shared control. Players of another team stay enemies. */
TEST(wc3_lobby_options, lobby_teammates_ally_each_other_both_ways) {
    lo_launch(WC3_GAME_OPTIONS_DEFAULT, true, NULL);
    T_EQ(game.clients[0].ps.team, 0u);
    T_EQ(game.clients[1].ps.team, 0u);
    T_EQ(game.clients[2].ps.team, 1u);
    T_EQ(game.clients[3].ps.team, 1u);
    T_EQ(level.alliances[0][1] & 0xFFu, LO_TEAM_ALLIANCES);
    T_EQ(level.alliances[1][0] & 0xFFu, LO_TEAM_ALLIANCES);
    T_EQ(level.alliances[2][3] & 0xFFu, LO_TEAM_ALLIANCES);
    T_EQ(level.alliances[0][2] & 0xFFu, 0u);
    T_EQ(level.alliances[3][1] & 0xFFu, 0u);
    lo_end();
}

/* Without Teams Together each player draws a free start location: every location once, and over several launches not
 * always the one config() set. */
TEST(wc3_lobby_options, start_locations_are_drawn_from_the_free_ones) {
    bool moved = false;
    FOR_LOOP(run, LO_RUNS) {
        uint32_t seen = 0;
        lo_launch(WC3_MAP_FOG_DEFAULT, true, NULL);
        FOR_LOOP(p, LO_PLAYERS) {
            T_ASSERT(lo_start(p) >= 0 && lo_start(p) < LO_PLAYERS);
            seen |= 1u << lo_start(p);
            moved |= lo_start(p) != (int32_t)p;
        }
        T_EQ(seen, 0xFu);
        lo_end();
    }
    T_ASSERT(moved);
}

/* Teams Together seats each team on locations the map ranks as each other's high-priority neighbours. */
TEST(wc3_lobby_options, teams_together_seats_teammates_on_near_locations) {
    FOR_LOOP(run, LO_RUNS) {
        lo_launch(WC3_MAP_TEAMS_TOGETHER | WC3_MAP_FOG_DEFAULT, true, NULL);
        T_EQ(lo_start(0) / 2, lo_start(1) / 2);
        T_EQ(lo_start(2) / 2, lo_start(3) / 2);
        T_ASSERT(lo_start(0) != lo_start(1));
        lo_end();
    }
}

/* A custom map's ForcePlayerStartLocation keeps the location config() gave. A direct +map seats nobody through a
 * lobby, and 1.29.2 still shuffled its unforced locations from the locked Test Map stream (#1190): the same
 * permutation every launch, not the script's own. */
TEST(wc3_lobby_options, forced_and_unseated_players_keep_their_start_location) {
    FOR_LOOP(run, LO_RUNS) {
        lo_launch(WC3_MAP_FOG_DEFAULT, true,
                  "function config takes nothing returns nothing\n"
                  "  local integer i = 0\n"
                  "  loop\n"
                  "    exitwhen i == 4\n"
                  "    call SetPlayerStartLocation(Player(i), i)\n"
                  "    set i = i + 1\n"
                  "  endloop\n"
                  "  call ForcePlayerStartLocation(Player(2), 0)\n"
                  "  call ForcePlayerStartLocation(Player(0), 2)\n"
                  "endfunction\n"
                  "function main takes nothing returns nothing\n"
                  "endfunction\n");
        T_EQ(lo_start(0), 2);
        T_EQ(lo_start(2), 0);
        T_ASSERT(lo_start(1) == 1 || lo_start(1) == 3);
        lo_end();
    }
    int32_t first[LO_PLAYERS];
    FOR_LOOP(run, 2) {
        uint32_t seen = 0;
        lo_launch(WC3_MAP_FOG_DEFAULT, false, NULL);
        FOR_LOOP(p, LO_PLAYERS) {
            T_ASSERT(lo_start(p) >= 0 && lo_start(p) < LO_PLAYERS);
            seen |= 1u << lo_start(p);
            if (!run) first[p] = lo_start(p);
            else T_EQ(lo_start(p), first[p]);
        }
        T_EQ(seen, 0xFu);
        T_EQ(level.alliances[0][1] & 0xFFu, 0u); /* and no lobby teams either */
        lo_end();
    }
}

/* Full Shared Unit Control: 1.29.2's Allies dialog grants only ALLIANCE_SHARED_CONTROL (measured), and the flag lets
 * that grant spend the owner's resources and show its resources, as the advanced grant does. */
TEST(wc3_lobby_options, full_shared_control_widens_the_basic_grant) {
    gameClient_t *viewer;
    edict_t *barracks;

    reset_entities();
    setup_test_world();
    viewer = &game.clients[0];
    barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64.0f, 64.0f);
    barracks->s.player = 1;
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_SHARED_CONTROL, true);
    level.setup.map_flags = 0;
    T_ASSERT(!G_UnitCanSpendResources(viewer, barracks));
    T_ASSERT(!G_CanViewTeamResources(0, 1));
    level.setup.map_flags = WC3_MAP_SHARED_ADVANCED_CONTROL;
    T_ASSERT(G_UnitCanSpendResources(viewer, barracks));
    T_ASSERT(G_CanViewTeamResources(0, 1));
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_SHARED_CONTROL, false);
    T_ASSERT(!G_UnitCanSpendResources(viewer, barracks)); /* the flag widens a grant, it is not one */
}

/* Always Visible turns fog and its black mask off for every player (1.29.2: IsFogEnabled and IsFogMaskEnabled
 * false); Default keeps both. */
TEST(wc3_lobby_options, always_visible_turns_fog_and_mask_off) {
    lo_launch(WC3_MAP_FOG_ALWAYS_VISIBLE, true, NULL);
    FOR_LOOP(p, LO_PLAYERS) T_EQ(game.clients[p].ps.rdflags & (RDF_NOFOG | RDF_NOFOGMASK), RDF_NOFOG | RDF_NOFOGMASK);
    lo_end();
    lo_launch(WC3_MAP_FOG_DEFAULT, true, NULL);
    FOR_LOOP(p, LO_PLAYERS) T_EQ(game.clients[p].ps.rdflags & (RDF_NOFOG | RDF_NOFOGMASK), 0u);
    lo_end();
}

/* Map Explored starts every cell explored and none visible, so only fog covers what no unit sees; Hide Terrain keeps
 * the map unexplored. */
TEST(wc3_lobby_options, map_explored_starts_every_cell_explored) {
    lo_fog = true;
    lo_launch(WC3_MAP_FOG_MAP_EXPLORED, true, NULL);
    T_ASSERT(level.fow.width > 0 && level.fow.height > 0);
    FOR_LOOP(p, LO_PLAYERS) {
        fowPlayerGrid_t const *grid = &level.fow.players[p];
        T_ASSERT(grid->explored[0] && grid->explored[level.fow.width * level.fow.height - 1]);
        T_ASSERT(!grid->visible[0]);
    }
    lo_end();
    G_FowShutdown();
    lo_launch(WC3_MAP_FOG_HIDE_TERRAIN, true, NULL);
    T_ASSERT(!level.fow.players[0].explored[0]);
    lo_end();
    G_FowShutdown();
    lo_fog = false;
}

/* Lock Teams in 1.29.2's Allies dialog (measured): Ally, Share Vision and Allied Victory stay as the lobby set them,
 * but a player still shares units with an ally, which grants ALLIANCE_SHARED_CONTROL (63 -> 127). No control toward
 * an enemy changes. */
TEST(wc3_lobby_options, lock_teams_still_lets_a_player_share_units_with_an_ally) {
    edict_t *p0;

    lo_launch(WC3_GAME_OPTIONS_DEFAULT, true, NULL);
    p0 = G_GetPlayerEntityByNumber(0);
    T_NOT_NULL(p0);
    UI_ShowAllies(p0);
    UI_AlliesToggle(p0, 1, ALLIANCE_PASSIVE);
    UI_AlliesToggle(p0, 1, ALLIANCE_SHARED_VISION);
    UI_AlliesToggle(p0, 1, ALLIANCE_SHARED_CONTROL);
    UI_AlliesToggle(p0, 2, ALLIANCE_PASSIVE);
    UI_AlliesToggle(p0, 2, ALLIANCE_SHARED_CONTROL);
    UI_AlliesToggleVictory(p0);
    UI_AlliesAccept(p0);
    T_EQ(level.alliances[0][1] & 0xFFu, LO_TEAM_ALLIANCES | (1u << ALLIANCE_SHARED_CONTROL));
    T_EQ(level.alliances[0][2] & 0xFFu, 0u);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_ALLIED_VICTORY], 0);
    lo_end();
}
#endif
