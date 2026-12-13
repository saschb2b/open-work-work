/* test_server_client_local_unassigned.c — a game started without a lobby (`map`, `+map`, the shot tool) leaves the
 * host's client without a lobby player (playernum MAX_PLAYERS), and signon plays it as player 0 (SV_ClientEdict).
 * gi.ClientIsLocal must name that player too: it answered "not local", so the score screen of such a game offered no
 * Save Replay (issue #1007, found on WarChasers) and a map's local-player code ran for nobody. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

static struct game_export scu_ge;
static edict_t scu_edicts[4];

static edict_t *scu_client_entity(uint32_t playernum) { return playernum < 4 ? &scu_edicts[playernum] : NULL; }

/* The host's own client, with no lobby player: connected (a map script's first frames), then spawned on edict 0. */
TEST(server_client_local, a_host_without_a_lobby_player_plays_player_0) {
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
    scu_ge = (struct game_export){ .ClientEntity = scu_client_entity };
    ge = &scu_ge;
    svs.num_clients = 1;
    svs.clients[0].state = cs_connected, svs.clients[0].playernum = MAX_PLAYERS;
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    T_ASSERT(SV_ClientIsLocal(&scu_edicts[0]));
    T_ASSERT(!SV_ClientIsLocal(&scu_edicts[1]));
    svs.clients[0].state = cs_spawned, svs.clients[0].edict = &scu_edicts[0];
    T_ASSERT(SV_ClientIsLocal(&scu_edicts[0]));
    svs.clients[0].netchan.remote_address.type = NA_IP; /* a network client without a player is nobody's host */
    T_ASSERT(!SV_ClientIsLocal(&scu_edicts[0]));
}
