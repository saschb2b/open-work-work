/* test_server_rejoin_eos.c — an Internet (EOS) player whose game crashed gets its slot back, as a LAN player does
 * (issue #553, docs/architecture/internet-rejoin.md). The host gives the NA_EOS guest a token at begin,
 * holds the slot when the connection is lost, and takes the guest back mid-game through the real connectionless entry
 * point (SV_ConnectionlessPacket) into its own map player. Internet guests used to get no token, and a connect over
 * NA_EOS after the game started was dropped ("Internet games admit lobby members before match start"). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

#define SRE_GUEST "eos:0002cccccccccccccccccccccccccccc" /* the guest's Product User ID, the same after a restart */

static struct {
    struct game_export ge;
    edict_t edicts[4];
    uint32_t calls[PLAYER_CONNECTION_GONE + 1], player;
    char oob[512];        /* the last connectionless datagram the host sent the guest, after its 0xffffffff marker */
    uint32_t oob_count;
} sre;

static edict_t *sre_client_entity(uint32_t playernum) { return &sre.edicts[playernum]; }
static void sre_client_begin(edict_t *ent) { (void)ent; }
static void sre_client_disconnect(edict_t *ent) { (void)ent; }
static void sre_connection(uint32_t player, playerConnection_t state, uint32_t minutes) {
    (void)minutes;
    sre.calls[state]++, sre.player = player;
}

/* Keep what the host sends the guest's EOS address out of band (client_connect, client_reject); nothing reaches a
 * transport, as in the server_net map transfer tests. */
static void sre_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    netadr_t guest;
    (void)netsrc;
    if (length < 4 || memcmp(data, "\xff\xff\xff\xff", 4) || !NET_StringToAdr(SRE_GUEST, 0, &guest) ||
        !NET_CompareAdr(&to, &guest))
        return;
    snprintf(sre.oob, sizeof(sre.oob), "%.*s", length - 4, (char const *)data + 4);
    sre.oob_count++;
}

/* A connect request over EOS as CL_SendConnectRequest sends it there: protocol, newline, userinfo, no attempt. */
static void sre_connect(netadr_t const *from, cstring_t userinfo) {
    uint8_t buf[512];
    int const n = snprintf((char *)buf + 4, sizeof(buf) - 4, "connect %d\n%s", BZ_PROTOCOL_VERSION, userinfo);
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = 4 + (uint32_t)n };
    memset(buf, 0xff, 4);
    SV_ConnectionlessPacket(from, &msg);
}

/* The client's "begin" through the server's command parser, as it arrives on the netchan. */
static void sre_begin(client_t *cl) {
    uint8_t buf[32];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, clc_stringcmd);
    MSG_WriteString(&msg, "begin");
    SV_ParseClientMessage(&msg, cl);
}

/* The client_t that holds map player `player` and is not a zombie, or NULL. */
static client_t *sre_holder(uint32_t player) {
    FOR_LOOP(i, svs.num_clients)
        if (svs.clients[i].state >= cs_connected && svs.clients[i].playernum == player) return &svs.clients[i];
    return NULL;
}

TEST(server_rejoin_eos, a_crashed_internet_guest_rejoins_its_own_slot) {
    struct game_export *old_ge = ge;
    netadr_t guest;
    char userinfo[256];
    client_t *cl;
    uint64_t token;

    memset(&sre, 0, sizeof(sre));
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sre.ge = (struct game_export){ .max_clients = 4, .ClientEntity = sre_client_entity, .ClientBegin = sre_client_begin,
        .ClientDisconnect = sre_client_disconnect, .PlayerConnection = sre_connection };
    ge = &sre.ge;
    NET_SetPacketHook(sre_hook);
    T_ASSERT(NET_StringToAdr(SRE_GUEST, 0, &guest));
    sv.state = ss_game, sv.loading_released = true;
    SV_RejoinReset(true);
    /* the host's own loopback client is player 0; the Internet guest plays map player 1 from lobby row 1 */
    svs.num_clients = 2;
    svs.clients[0] = (client_t){ .state = cs_spawned, .playernum = 0, .lobby_slot = 0, .name = "Host" };
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    svs.clients[1] = (client_t){ .state = cs_connected, .playernum = 1, .lobby_slot = 1, .name = "Guest" };
    svs.clients[1].netchan.remote_address = guest;
    FOR_LOOP(i, 2) SZ_Init(&svs.clients[i].netchan.message, svs.clients[i].netchan.message_buf, MAX_MSGLEN);

    sre_begin(&svs.clients[1]);
    token = svs.rejoin.players[1].token;
    T_ASSERT(token != 0); /* svc_rejoin: the Internet guest keeps a token as a LAN guest does */
    T_STREQ(svs.rejoin.players[1].name, "Guest");

    SV_DropClient(&svs.clients[1]); /* the P2P connection closed: its game crashed */
    T_EQ(sre.calls[PLAYER_CONNECTION_LOST], 1); T_EQ(sre.player, 1);
    T_ASSERT(svs.rejoin.players[1].away);
    T_EQ(sre.calls[PLAYER_CONNECTION_GONE], 0);

    /* Restarted, the same install has the same Product User ID; it connects mid-game with the token. */
    snprintf(userinfo, sizeof(userinfo), "\\name\\Guest\\game\\%016llx\\rejoin\\%016llx",
             (unsigned long long)svs.rejoin.game, (unsigned long long)token);
    sre_connect(&guest, userinfo);
    T_NOT_NULL(cl = sre_holder(1));
    if (!cl) goto done;
    T_ASSERT(NET_CompareAdr(&cl->netchan.remote_address, &guest));
    T_EQ(cl->lobby_slot, 1); T_STREQ(cl->name, "Guest");
    T_EQ(sre.oob_count, 1); T_ASSERT(!strncmp(sre.oob, "client_connect", 14));

    /* EOS resends the request until the reply arrives; every copy still ends with one client for player 1. */
    sre_connect(&guest, userinfo);
    T_NOT_NULL(cl = sre_holder(1));
    if (!cl) goto done;
    T_EQ(svs.rejoin.players[1].client, (uint32_t)(cl - svs.clients));

    sre_begin(cl);
    T_EQ(cl->state, cs_spawned); T_EQ(cl->playernum, 1); /* its commands act for its own units again */
    T_EQ(sre.calls[PLAYER_CONNECTION_RETURNED], 1); T_EQ(sre.player, 1);
    T_ASSERT(!svs.rejoin.players[1].away); T_EQ(svs.rejoin.players[1].token, token);

done:
    NET_SetPacketHook(NULL);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = old_ge;
}

/* A wrong token is refused with the host's reason, which an EOS client reads (its connect carries no attempt), and a
 * connect without a token still cannot enter a running Internet game. */
TEST(server_rejoin_eos, a_wrong_token_is_refused_and_strangers_stay_out) {
    struct game_export *old_ge = ge;
    netadr_t guest;
    char userinfo[256];

    memset(&sre, 0, sizeof(sre));
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sre.ge = (struct game_export){ .max_clients = 4, .ClientEntity = sre_client_entity, .ClientBegin = sre_client_begin,
        .ClientDisconnect = sre_client_disconnect, .PlayerConnection = sre_connection };
    ge = &sre.ge;
    NET_SetPacketHook(sre_hook);
    T_ASSERT(NET_StringToAdr(SRE_GUEST, 0, &guest));
    sv.state = ss_game, sv.loading_released = true;
    SV_RejoinReset(true);
    svs.rejoin.players[1] = (rejoinSlot_t){ .token = 0x1234, .name = "Guest", .lobby_slot = 1, .client = MAX_CLIENTS,
                                            .away = true };

    snprintf(userinfo, sizeof(userinfo), "\\name\\Guest\\game\\%016llx\\rejoin\\%016llx",
             (unsigned long long)svs.rejoin.game, 0x1235ull);
    sre_connect(&guest, userinfo);
    T_EQ(sre.oob_count, 1);
    T_STREQ(sre.oob, "client_reject " BZ_XSTR(BZ_PROTOCOL_VERSION) " 0\nThe host does not know this player in this game.");
    T_NULL(sre_holder(1));
    sre_connect(&guest, "\\name\\Guest");
    T_EQ(sre.oob_count, 1); T_EQ(svs.num_clients, 0); /* no token: dropped as before */

    NET_SetPacketHook(NULL);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = old_ge;
}
