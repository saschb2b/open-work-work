/* test_server_client_local_leave.c — SESSION_LEAVE_CLIENT / SV_LeaveClient (issue #1049): drops only the leaving remote
 * client immediately without holding its slot for rejoin, fires PLAYER_CONNECTION_GONE (never LOST), ignores the
 * local loopback host, and on a shared seat drops only the remote guest without firing PLAYER_CONNECTION_GONE. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

static struct game_export sllv_ge;
static edict_t sllv_edicts[4];
static uint32_t sllv_disconnects, sllv_lost, sllv_gone, sllv_gone_player;
static edict_t *sllv_disconnected_ent;

static void sllv_disconnect(edict_t *ent) { sllv_disconnects++; sllv_disconnected_ent = ent; }
static void sllv_connection(uint32_t player, playerConnection_t state, uint32_t hold) {
    (void)hold;
    if (state == PLAYER_CONNECTION_LOST) sllv_lost++;
    else if (state == PLAYER_CONNECTION_GONE) sllv_gone++, sllv_gone_player = player;
}
static void sllv_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) {
    (void)ent; (void)view; (void)event;
}

static void sllv_setup(void) {
    memset(&svs, 0, sizeof(svs));
    memset(&sv, 0, sizeof(sv));
    sllv_disconnects = sllv_lost = sllv_gone = 0;
    sllv_gone_player = MAX_PLAYERS;
    sllv_disconnected_ent = NULL;
    sllv_ge = (struct game_export){
        .ClientDisconnect = sllv_disconnect,
        .PlayerConnection = sllv_connection,
        .ClientView = sllv_client_view,
    };
    ge = &sllv_ge;
    sv.state = ss_game;
    FOR_LOOP(i, 4) sllv_edicts[i].s.number = i;
    svs.rejoin.game = 0x123456789abcdef0ULL;
    svs.num_clients = 3;
    /* Slot 0: local loopback host on player 0. */
    svs.clients[0].state = cs_spawned;
    svs.clients[0].playernum = 0;
    svs.clients[0].edict = &sllv_edicts[0];
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    /* Slot 1: remote guest on player 1 with an active rejoin token. */
    svs.clients[1].state = cs_spawned;
    svs.clients[1].playernum = 1;
    svs.clients[1].edict = &sllv_edicts[1];
    svs.clients[1].netchan.remote_address.type = NA_IP;
    svs.rejoin.players[1] = (rejoinSlot_t){ .token = 11, .client = 1, .name = "Guest1" };
    /* Slot 2: second remote guest on player 2. */
    svs.clients[2].state = cs_spawned;
    svs.clients[2].playernum = 2;
    svs.clients[2].edict = &sllv_edicts[2];
    svs.clients[2].netchan.remote_address.type = NA_IP;
    svs.rejoin.players[2] = (rejoinSlot_t){ .token = 22, .client = 2, .name = "Guest2" };
}

TEST(server_leave_client, drops_only_leaving_guest_without_rejoin_hold_and_ignores_host) {
    sllv_setup();
    /* Local loopback host is never dropped by SESSION_LEAVE_CLIENT. */
    SV_RequestSession(SESSION_LEAVE_CLIENT, "0");
    T_EQ(svs.clients[0].state, cs_spawned);
    T_EQ(sllv_disconnects, 0u);
    T_EQ(sllv_gone, 0u);

    /* Remote guest 1 leaves voluntarily: dropped immediately, marked gone (no LOST/rejoin hold), host & guest 2 stay. */
    SV_RequestSession(SESSION_LEAVE_CLIENT, "1");
    T_EQ(svs.clients[0].state, cs_spawned);
    T_EQ(svs.clients[1].state, cs_zombie);
    T_EQ(svs.clients[2].state, cs_spawned);
    T_EQ(sllv_disconnects, 1u);
    T_EQ(sllv_disconnected_ent, &sllv_edicts[1]);
    T_EQ(sllv_lost, 0u);
    T_EQ(sllv_gone, 1u);
    T_EQ(sllv_gone_player, 1u);
    T_ASSERT(svs.rejoin.players[1].gone);
    T_ASSERT(!svs.rejoin.players[1].away);
    T_ASSERT(!svs.rejoin.players[2].gone);
}

TEST(server_leave_client, shared_seat_guest_drops_only_remote_connection) {
    sllv_setup();
    /* Guest 1 shares seat 0 with the local host. */
    svs.clients[1].playernum = 0;
    svs.clients[1].edict = &sllv_edicts[0];
    svs.rejoin.players[0] = (rejoinSlot_t){ .token = 99, .client = 1, .name = "CoopGuest" };
    sv.command_client = &svs.clients[1];
    SV_RequestSession(SESSION_LEAVE_CLIENT, "0");
    sv.command_client = NULL;
    T_EQ(svs.clients[0].state, cs_spawned);
    T_EQ(svs.clients[1].state, cs_zombie);
    T_EQ(sllv_disconnects, 0u);
    T_EQ(sllv_gone, 0u);
    T_EQ(svs.rejoin.players[0].client, (uint32_t)MAX_CLIENTS);
}
