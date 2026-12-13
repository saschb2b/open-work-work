#ifdef BZ_TESTS
/*
 * t_forced_start_camera.c — the first camera of a player config() forces onto a start location it also moved.
 *
 * DotA v6.78c's W3I puts the Sentinel's start at its base (-6912, -7744), and its config() moves every start location
 * to the taverns (DefineStartLocation(0..9, -6990, 6840)) and forces each player onto one (ForcePlayerStartLocation).
 * 1.29.2 starts every player's camera at the taverns. Ours stayed where the W3I put it, because after config() only a
 * start location the lobby drew moved the camera (docs/games/warcraft-3/lobby-options.md).
 */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define FSC_W3I_X 100.0f // world units; the W3I's start for both players, where the camera begins
#define FSC_X 300.0f     // world units; start location 0's x as config() defines it
#define FSC_Y 400.0f     // world units; start location 0's y as config() defines it

static char const fsc_config[] =
    "function config takes nothing returns nothing\n"
    "  call DefineStartLocation(0, 300.0, 400.0)\n"
    "  call DefineStartLocation(1, 300.0, 400.0)\n"
    "  call SetPlayerStartLocation(Player(1), 0)\n"
    "  call ForcePlayerStartLocation(Player(1), 0)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

TEST(wc3_forced_start_camera, a_forced_player_starts_at_the_location_config_defined) {
    static char marker[] = "function config takes nothing returns nothing\n";
    gameClient_t *client = game.clients + 1;
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    level.scriptsConfigured = false;
    memset(&level.setup, 0, sizeof(level.setup));
    info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, 2) {
        info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true,
                                          .startingPosition = { FSC_W3I_X, FSC_W3I_X } };
        game.clients[i].mapplayer = &info->players[i];
        game.clients[i].connected = true;
        game.clients[i].camera.state.position = info->players[i].startingPosition; /* as G_SpawnEntities seats it */
    }
    G_GameOptionsInitMap(info);
    T_ASSERT(run_test_jass(fsc_config));
    info->mapscript = marker;
    G_RunMapConfig();
    info->mapscript = NULL;
    T_ASSERT(level.scriptsConfigured);
    T_EQ(client->ps.start_location, 0);
    T_FEQ(client->camera.state.position.x, FSC_X, 0.001f);
    T_FEQ(client->camera.state.position.y, FSC_Y, 0.001f);
    FOR_LOOP(i, 2) game.clients[i].mapplayer = NULL;
}
#endif
