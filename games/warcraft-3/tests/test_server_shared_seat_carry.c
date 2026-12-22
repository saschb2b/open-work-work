/* test_server_shared_seat_carry.c — the co-op campaign's guest follows the host into the next mission (issue #1319;
 * docs/games/warcraft-3/coop-campaign.md). A running game's next level (a campaign's ChangeLevel, SV_Map from a game)
 * kept only the host's own client: the Share Units guest got svc_disconnect and went back to its menu after the first
 * mission. The guests that share the host's seat now reconnect into the next map on that seat; a player of a seat of
 * its own is still told the game is over, as the level has no place for it. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

static struct {
    struct game_export ge;
    edict_t edicts[4];
    uint32_t loads;
} sgc;

static edict_t *sgc_client_entity(uint32_t playernum) { return playernum < 4 ? &sgc.edicts[playernum] : NULL; }
static void sgc_client_disconnect(edict_t *ent) { (void)ent; }
static void sgc_connection(uint32_t player, playerConnection_t state, uint32_t minutes) { (void)player, (void)state, (void)minutes; }
static void sgc_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static uint32_t sgc_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent, (void)data, (void)size; return 0; }
static void sgc_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) { (void)ent, (void)view, (void)event; }
static cstring_t sgc_theme_value(cstring_t value) { return value; }

/* The loading screen SV_Map sends before the world loads: one layout, as the game's PrepareMap writes it. */
static bool sgc_prepare_map(cstring_t filename) {
    (void)filename;
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_LOADING);
    MSG_WriteLong(&sv.multicast, 0), MSG_WriteShort(&sv.multicast, 0);
    return true;
}
static bool sgc_load_map(cstring_t filename, mapLoadYield_t yield) { (void)filename, (void)yield; sgc.loads++; return true; }

/* The first mission running: the host (client 0, loopback) and its Share Units guest (client 1) on map player 0, and
 * a LAN player of its own (client 2) on map player 1. */
static void sgc_game(void) {
    SAFE_DELETE(sv.loading.data, MemFree);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sgc, 0, sizeof(sgc)), memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    sgc.ge = (struct game_export){ .max_clients = 4, .edicts = sgc.edicts, .edict_size = sizeof(edict_t),
        .num_edicts = 4, .max_edicts = 4, .ClientEntity = sgc_client_entity, .ClientDisconnect = sgc_client_disconnect,
        .PlayerConnection = sgc_connection, .ClientView = sgc_client_view, .CustomizeEntity = sgc_customize,
        .WriteClientDatagram = sgc_datagram, .PrepareMap = sgc_prepare_map, .LoadMap = sgc_load_map, .GetThemeValue = sgc_theme_value };
    ge = &sgc.ge;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    sv.state = ss_game, svs.num_clients = 3;
    FOR_LOOP(i, 3) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = i == 2, cl->lobby_slot = i, cl->edict = &sgc.edicts[i == 2], cl->view = i == 1;
        cl->netchan.remote_address.type = i ? NA_IP : NA_LOOPBACK;
        snprintf(cl->name, sizeof(cl->name), "%s", (cstring_t[]){ "Host", "Guest", "Other" }[i]);
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    NET_StringToAdr("192.168.7.9", PORT_SERVER, &svs.clients[1].netchan.remote_address);
    NET_StringToAdr("192.168.7.10", PORT_SERVER, &svs.clients[2].netchan.remote_address);
}

/* A connection of the next map by its name, or with NULL the host's own (loopback, connected again by SV_Map). */
static client_t const *sgc_find(cstring_t name) {
    FOR_LOOP(i, svs.num_clients) {
        client_t const *cl = &svs.clients[i];
        if (cl->state >= cs_connected && (name ? !strcmp(cl->name, name) : cl->netchan.remote_address.type == NA_LOOPBACK))
            return cl;
    }
    return NULL;
}

/* The next mission keeps the guest on the host's seat: it reconnects (cs_connected, as at a lobby's start, and is sent
 * the loading screen and then the map) on the host's player, at its own address. */
TEST(server_shared_seat_carry, the_guest_follows_the_host_into_the_next_mission) {
    client_t const *host, *guest;

    sgc_game();
    SV_Map("Maps\\Campaign\\Human02.w3m");
    SV_ReplayStop(); /* SV_Map arms the host's recorder: left so, it recorded a later test's game */
    T_EQ(sv.state, ss_game);
    T_EQ(sgc.loads, 1);
    host = sgc_find(NULL);
    guest = sgc_find("Guest");
    T_ASSERT(host != NULL);
    T_ASSERT(guest != NULL);
    if (!host || !guest) return;
    T_EQ(guest->state, cs_connected);
    T_EQ(guest->netchan.remote_address.type, NA_IP);
    T_ASSERT(NET_CompareAdr(&guest->netchan.remote_address, &(netadr_t){ 0 }) == false);
    T_EQ(SV_ClientPlayerNumber(guest), SV_ClientPlayerNumber(host));
    T_ASSERT(SV_SeatShared(guest));
    T_ASSERT(guest->netchan.outgoing_sequence > 0); /* it was sent the next map's loading screen */
}

/* A player of a seat of its own has no place in a campaign's next level: it is still let go. */
TEST(server_shared_seat_carry, a_player_of_another_seat_is_let_go) {
    sgc_game();
    SV_Map("Maps\\Campaign\\Human02.w3m");
    SV_ReplayStop();
    T_ASSERT(sgc_find("Other") == NULL);
    T_ASSERT(sgc_find(NULL) != NULL);
}
