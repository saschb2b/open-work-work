/* test_server_shared_seat_rejoin.c — a co-op campaign guest whose connection drops comes back to the running mission
 * through the LAN list (issue #1321, docs/games/warcraft-3/coop-campaign.md). A shared seat's connection got no rejoin
 * token, so its game could never claim the seat again. It now gets one when it begins; while it is away the host plays
 * on (the player neither waits nor leaves, and the game hears nothing), and a connect carrying the token seats it on
 * the host's player again, as LAN rejoin does for a player of its own (docs/architecture/network.md, "LAN rejoin"). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

static struct {
    struct game_export ge;
    edict_t edicts[4];
    gameClient_t seat;
    uint32_t disconnects, connections;
} ssr;

static edict_t *ssr_client_entity(uint32_t playernum) { return playernum < 4 ? &ssr.edicts[playernum] : NULL; }
static void ssr_client_disconnect(edict_t *ent) { (void)ent; ssr.disconnects++; }
static void ssr_connection(uint32_t player, playerConnection_t state, uint32_t minutes) { (void)player, (void)state, (void)minutes; ssr.connections++; }
static void ssr_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) { (void)ent, (void)view, (void)event; }

/* Map player 0 played by the host (client 0, loopback) and a LAN guest "Guest" (client 1) on its Share Units row. */
static void ssr_game(void) {
    memset(&ssr, 0, sizeof(ssr)), memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    ssr.ge = (struct game_export){ .max_clients = 4, .edicts = ssr.edicts, .edict_size = sizeof(edict_t),
        .num_edicts = 4, .max_edicts = 4, .ClientEntity = ssr_client_entity, .ClientDisconnect = ssr_client_disconnect,
        .PlayerConnection = ssr_connection, .ClientView = ssr_client_view };
    ge = &ssr.ge;
    ssr.edicts[0].client = &ssr.seat;
    sv.state = ss_game, svs.num_clients = 2;
    SV_RejoinReset(true);
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = 0, cl->lobby_slot = i, cl->edict = &ssr.edicts[0], cl->view = i;
        cl->netchan.remote_address.type = i ? NA_IP : NA_LOOPBACK;
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    NET_StringToAdr("192.168.7.9", PORT_SERVER, &svs.clients[1].netchan.remote_address);
    snprintf(svs.clients[0].name, sizeof(svs.clients[0].name), "Host");
    snprintf(svs.clients[1].name, sizeof(svs.clients[1].name), "Guest");
}

TEST(server_shared_seat_rejoin, the_guest_gets_a_token_and_keeps_it_while_away) {
    char userinfo[256];
    cstring_t reason = NULL;

    ssr_game();
    SV_RejoinBegin(&svs.clients[0]); /* the host plays on this machine: it never needs one */
    T_EQ(svs.rejoin.players[0].token, 0);
    SV_RejoinBegin(&svs.clients[1]);
    T_ASSERT(svs.rejoin.players[0].token != 0);
    T_EQ(svs.rejoin.players[0].client, 1);
    T_EQ(svs.rejoin.players[0].lobby_slot, 1);
    T_STREQ(svs.rejoin.players[0].name, "Guest");
    SV_DropClient(&svs.clients[1]);
    /* the host plays on: the game hears nothing, the player neither waits nor is given up */
    T_EQ(ssr.disconnects, 0);
    T_EQ(ssr.connections, 0);
    T_ASSERT(!svs.rejoin.players[0].away && !svs.rejoin.players[0].gone);
    T_EQ(svs.rejoin.players[0].client, MAX_CLIENTS);
    svs.realtime += 3600000; /* an hour later the seat still takes the guest back */
    SV_RejoinFrame();
    T_EQ(ssr.connections, 0);
    snprintf(userinfo, sizeof(userinfo), "\\name\\Guest\\game\\%016llx\\rejoin\\%016llx",
             (unsigned long long)svs.rejoin.game, (unsigned long long)svs.rejoin.players[0].token);
    T_EQ(SV_RejoinFind(userinfo, &reason), 0);
}

/* The guest's restarted game connects with its token: a new connection on player 0 and the Share Units row, which
 * begins as a machine of the shared seat again; the game is not told the player returned, since it never left. */
TEST(server_shared_seat_rejoin, a_rejoin_seats_the_guest_on_the_hosts_player) {
    char userinfo[256];
    netadr_t from;

    ssr_game();
    SV_RejoinBegin(&svs.clients[1]);
    SV_DropClient(&svs.clients[1]);
    snprintf(userinfo, sizeof(userinfo), "\\name\\Guest\\game\\%016llx\\rejoin\\%016llx",
             (unsigned long long)svs.rejoin.game, (unsigned long long)svs.rejoin.players[0].token);
    NET_StringToAdr("192.168.7.9", 27911, &from);
    SV_DirectConnect(&from, userinfo, 7);
    client_t *cl = SV_FindClientByAddr(&from);
    T_NOT_NULL(cl);
    if (!cl) return;
    T_EQ(cl->playernum, 0);
    T_EQ(cl->lobby_slot, 1);
    cl->state = cs_spawned, cl->edict = &ssr.edicts[0];
    T_ASSERT(SV_SeatShared(cl));
    SV_RejoinBegin(cl);
    T_EQ(svs.rejoin.players[0].client, (uint32_t)(cl - svs.clients));
    T_EQ(ssr.connections, 0);
    T_EQ(svs.clients[0].state, cs_spawned); /* the host's own connection was never touched */
}
