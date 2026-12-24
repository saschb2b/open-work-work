/* test_server_shared_seat.c — two machines play one map player (co-op campaign, issue #558; the owner's decision of
 * 2026-12-14: a second human shares control of the one campaign player). A lobby row on LOBBY_TEAM_SHARED names the
 * host's map player; the guest who takes it is seated on the host's game client, so the game sees one player: both
 * machines' orders reach that player's units, both get its snapshot (vision, HUD stats, resources) and every message
 * the game sends it. The first connection alone got the game's unicasts, owner sounds and pings before, and a guest
 * leaving would have made the game drop the player. docs/games/warcraft-3/coop-campaign.md. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

static struct {
    struct game_export ge;
    edict_t edicts[4];
    gameClient_t *seat; /* the game client of map player 0 */
    uint32_t disconnects, connections, inputs;
    edict_t *input_ent;
} sss;

static edict_t *sss_client_entity(uint32_t playernum) { return playernum < 4 ? &sss.edicts[playernum] : NULL; }
static void sss_client_disconnect(edict_t *ent) { (void)ent; sss.disconnects++; }
static void sss_connection(uint32_t player, playerConnection_t state, uint32_t minutes) {
    (void)player, (void)state, (void)minutes;
    sss.connections++;
}
static void sss_client_input(edict_t *ent, inputCmd_t const *cmd) { (void)cmd; sss.inputs++, sss.input_ent = ent; }
static void sss_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) { (void)ent, (void)view, (void)event; }

/* A game on map player 0 played by the host (client 0, loopback) and a LAN guest (client 1) on its shared row. */
static void sss_game(void) {
    static gameClient_t seat;
    memset(&sss, 0, sizeof(sss)), memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    memset(&seat, 0, sizeof(seat));
    sss.seat = &seat;
    sss.ge = (struct game_export){ .max_clients = 4, .edicts = sss.edicts, .edict_size = sizeof(edict_t),
        .num_edicts = 4, .ClientEntity = sss_client_entity, .ClientDisconnect = sss_client_disconnect,
        .PlayerConnection = sss_connection, .ClientInput = sss_client_input, .ClientView = sss_client_view };
    ge = &sss.ge;
    sss.edicts[0].client = &seat;
    seat.ps.number = 0, seat.ps.stats[0] = 750; /* the player's gold, say: one value for both machines */
    sv.state = ss_game, svs.rejoin.game = 0x1234, svs.num_clients = 2;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = 0, cl->lobby_slot = i, cl->edict = &sss.edicts[0];
        cl->netchan.remote_address.type = i ? NA_IP : NA_LOOPBACK;
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    NET_StringToAdr("192.168.7.9", PORT_SERVER, &svs.clients[1].netchan.remote_address);
}

TEST(server_shared_seat, the_players_unicast_reaches_both_machines) {
    sss_game();
    sv.defer_unicast = true; /* queued as at begin, so the test reads each connection's message */
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_INFOPANEL);
    PF_Unicast(&sss.edicts[0]);
    /* The guest's HUD is resent until it has it; the host's own machine loses nothing. */
    sizeBuf_t *const to[2] = { &svs.clients[0].netchan.message, Netchan_Reliable(&svs.clients[1].netchan) };
    FOR_LOOP(i, 2) {
        T_EQ(to[i]->cursize, 2);
        to[i]->readcount = 0;
        T_EQ(MSG_ReadByte(to[i]), svc_layout);
        T_EQ(MSG_ReadByte(to[i]), LAYER_INFOPANEL);
    }
    T_EQ(sv.multicast.cursize, 0);
    svs.clients[1].edict = &sss.edicts[1]; /* another player's machine gets nothing of player 0's */
    SZ_Clear(to[0]), SZ_Clear(to[1]);
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&sss.edicts[0]);
    T_EQ(to[0]->cursize, 1);
    T_EQ(to[1]->cursize, 0); T_EQ(svs.clients[1].netchan.message.cursize, 0);
}

TEST(server_shared_seat, the_players_own_sounds_reach_both_machines) {
    sss_game();
    sss.edicts[3].s.player = 0; /* a unit of player 0 answering an order */
    SV_StartSound(NULL, &sss.edicts[3], CHAN_VOICE | CHAN_OWNER, 118, 1, 0, 0);
    FOR_LOOP(i, 2) {
        sizeBuf_t *msg = &svs.clients[i].netchan.message;
        msg->readcount = 0;
        T_EQ(MSG_ReadByte(msg), svc_sound);
        T_EQ(MSG_ReadByte(msg), SND_ATTENUATION);
        T_EQ(MSG_ReadShort(msg), 118);
    }
}

/* Orders: each machine's input reaches the one game client, so either commands the player's units. Vision and HUD:
 * each machine's snapshot is that game client's player state. */
TEST(server_shared_seat, both_machines_order_and_see_as_the_one_player) {
    uint8_t buf[64];
    sizeBuf_t msg;

    sss_game();
    FOR_LOOP(i, 2) {
        SZ_Init(&msg, buf, sizeof(buf));
        MSG_WriteByte(&msg, clc_camera_position);
        MSG_WriteFloat(&msg, 128.0f * (float)i), MSG_WriteFloat(&msg, 64.0f);
        SV_ParseClientMessage(&msg, &svs.clients[i]);
        T_EQ(sss.inputs, i + 1);
        T_ASSERT(sss.input_ent == &sss.edicts[0]);
        SV_BuildClientFrame(&svs.clients[i]);
        T_EQ(svs.clients[i].frames[0].ps.number, 0);
        T_EQ(svs.clients[i].frames[0].ps.stats[0], 750);
    }
}

TEST(server_shared_seat, the_player_stays_while_one_machine_plays_it) {
    sss_game();
    SV_RejoinBegin(&svs.clients[1]); /* a shared seat's guest gets a token to come back with (#1321)... */
    T_ASSERT(svs.rejoin.players[0].token != 0);
    SV_DropClient(&svs.clients[1]);
    T_EQ(sss.disconnects, 0);
    T_EQ(sss.connections, 0);
    T_ASSERT(!svs.rejoin.players[0].gone && !svs.rejoin.players[0].away); /* ...but its player never waits for it */
    T_EQ(svs.clients[0].state, cs_spawned);
    SV_DropClient(&svs.clients[0]); /* the last machine on the seat: the player leaves the game */
    T_EQ(sss.disconnects, 1);
}

/* The host's lobby: its own row on map player 0 and a shared row on the same map player. A joining guest takes the
 * shared row, plays map player 0, and the game's player 0 keeps the host's name and race. */
TEST(server_shared_seat, a_guest_on_the_shared_row_plays_the_hosts_map_player) {
    mapInfo_t info;

    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs)), memset(&info, 0, sizeof(info));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 2, svs.num_clients = 2;
    svs.lobby.slots[0] = (lobbySlot_t){ .visible = true, .occupied = true, .client = 0, .map_player = 0,
        .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceHuman, .team = 0, .color = 0, .handicap = 100, .name = "Host" };
    svs.lobby.slots[1] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = 0,
        .type = LOBBY_SLOT_OPEN, .team = LOBBY_TEAM_SHARED, .color = 0, .handicap = 100, .name = "Open" };
    svs.clients[0].state = svs.clients[1].state = cs_connected;
    svs.clients[0].lobby_slot = 0, svs.clients[0].playernum = 0;
    snprintf(svs.clients[1].name, sizeof(svs.clients[1].name), "Guest");
    T_ASSERT(SV_LobbyAssignClient(1, false));
    T_EQ(svs.clients[1].lobby_slot, 1);
    T_EQ(svs.clients[1].playernum, 0);
    T_ASSERT(SV_SeatShared(&svs.clients[1]));
    T_STREQ(svs.lobby.slots[1].name, "Guest");
    T_EQ(svs.lobby.slots[1].color, 0); /* a shared row takes no colour of its own */
    info.players[0].used = true, info.players[0].playerType = kPlayerTypeHuman;
    SV_ApplyLobbySettings(&info);
    T_EQ(info.players[0].playerType, kPlayerTypeHuman);
    T_EQ(info.players[0].playerRace, kPlayerRaceHuman);
    T_STREQ(info.players[0].playerName, "Host");
    T_ASSERT(!info.players[0].lobbyObserver);
    MemFree(info.players[0].playerName);
}
