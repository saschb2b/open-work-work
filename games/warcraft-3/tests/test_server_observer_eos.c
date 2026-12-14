/* test_server_observer_eos.c — a third player joins a running Internet (EOS) 1v1 as an observer from the Internet
 * list (issue #1260, beyond 1.29.2; docs/architecture/internet-observers.md). While the game takes a late observer
 * the host lists its room again with the game's id (SV_ObserveGame, what Online_Watch publishes), and the watcher's
 * connect, as CL_RejoinUserinfo writes it for that row, reaches SV_ObserveConnect through the real connectionless
 * entry point. A connect over NA_EOS after Start used to be dropped whatever it asked ("Internet games admit lobby
 * members before match start"). Nothing reaches a transport: the packet hook keeps what the host answers. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

void test_client_stubs_clear_cvars(void);

#define SOE_GUEST "eos:0002bbbbbbbbbbbbbbbbbbbbbbbbbbbb"   /* the 1v1's other player, a room member since the lobby */
#define SOE_WATCHER "eos:0003aaaaaaaaaaaaaaaaaaaaaaaaaaaa" /* the third player, who joined the listed room */
#define SOE_GAME 0xe0bull // the running game's id; its room lists it as 16 hex digits
#define SOE_PLAYERS 2     // map players 0 and 1 play the 1v1; the game takes observers from 2 on

static struct {
    struct game_export ge;
    edict_t edicts[8];
    bool allowed;     /* the host checked Join In Progress */
    uint32_t seated;  /* the map player the game last seated an observer on */
    char oob[512];    /* the last connectionless datagram the host sent the watcher, after its 0xffffffff marker */
    uint32_t oob_count;
} soe;

static edict_t *soe_client_entity(uint32_t playernum) { return &soe.edicts[playernum]; }
static void soe_client_begin(edict_t *ent) { (void)ent; }
static void soe_client_disconnect(edict_t *ent) { (void)ent; }
static bool soe_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) {
    if (!soe.allowed || player < SOE_PLAYERS) return false;
    if (name) soe.seated = player;
    if (delay) *delay = 0; /* watched live: sv_delay.c's broadcast delay is the LAN path's, tested there */
    return true;
}

static void soe_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    netadr_t watcher;
    (void)netsrc;
    if (length < 4 || memcmp(data, "\xff\xff\xff\xff", 4) || !NET_StringToAdr(SOE_WATCHER, 0, &watcher) ||
        !NET_CompareAdr(&to, &watcher))
        return;
    snprintf(soe.oob, sizeof(soe.oob), "%.*s", length - 4, (char const *)data + 4);
    soe.oob_count++;
}

/* A connect request over EOS as CL_SendConnectRequest sends it there: protocol, newline, userinfo, no attempt. */
static void soe_connect(cstring_t userinfo) {
    netadr_t from;
    uint8_t buf[512];
    int const n = snprintf((char *)buf + 4, sizeof(buf) - 4, "connect %d\n%s", BZ_PROTOCOL_VERSION, userinfo);
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = 4 + (uint32_t)n };
    memset(buf, 0xff, 4);
    T_ASSERT(NET_StringToAdr(SOE_WATCHER, 0, &from));
    SV_ConnectionlessPacket(&from, &msg);
}

/* The client_t that holds map player `player` and is not a zombie, or NULL. */
static client_t *soe_holder(uint32_t player) {
    FOR_LOOP(i, svs.num_clients)
        if (svs.clients[i].state >= cs_connected && svs.clients[i].playernum == player) return &svs.clients[i];
    return NULL;
}

/* A running Internet 1v1: the host on loopback (player 0) and an EOS guest (player 1, with its rejoin token). */
static void soe_game(bool allowed) {
    memset(&soe, 0, sizeof(soe));
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    test_client_stubs_clear_cvars();
    Cvar_Set("online_mode", "1");
    soe.ge = (struct game_export){ .max_clients = 8, .max_edicts = 8, .edict_size = sizeof(edict_t),
        .edicts = soe.edicts, .num_edicts = 8, .ClientEntity = soe_client_entity, .ClientBegin = soe_client_begin,
        .ClientDisconnect = soe_client_disconnect, .ObserverSeat = soe_observer_seat };
    ge = &soe.ge;
    soe.allowed = allowed, soe.seated = MAX_PLAYERS;
    NET_SetPacketHook(soe_hook);
    SV_RejoinReset(false);
    sv.state = ss_game, sv.loading_released = true, svs.rejoin.game = SOE_GAME, svs.num_clients = SOE_PLAYERS;
    svs.clients[0] = (client_t){ .state = cs_spawned, .playernum = 0, .lobby_slot = 0, .name = "Host" };
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    svs.clients[1] = (client_t){ .state = cs_spawned, .playernum = 1, .lobby_slot = 1, .name = "Guest" };
    T_ASSERT(NET_StringToAdr(SOE_GUEST, 0, &svs.clients[1].netchan.remote_address));
    FOR_LOOP(i, SOE_PLAYERS) SZ_Init(&svs.clients[i].netchan.message, svs.clients[i].netchan.message_buf, MAX_MSGLEN);
    svs.rejoin.players[1].token = 0x77, svs.rejoin.players[1].client = 1;
}

static void soe_done(struct game_export *old_ge) {
    NET_SetPacketHook(NULL);
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = old_ge;
}

/* The client's "begin" through the server's command parser, as it arrives on the netchan. */
static void soe_begin(client_t *cl) {
    uint8_t buf[32];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, clc_stringcmd);
    MSG_WriteString(&msg, "begin");
    SV_ParseClientMessage(&msg, cl);
}

TEST(server_observer_eos, a_third_player_watches_a_running_internet_1v1_from_the_list) {
    struct game_export *old_ge = ge;
    char id[17], userinfo[256];
    netadr_t watcher;
    client_t *cl;

    soe_game(true);
    T_ASSERT(SV_ObserveGame(id, sizeof(id))); /* the room is listed again, naming this game */
    T_STREQ(id, "0000000000000e0b");
    snprintf(userinfo, sizeof(userinfo), "\\name\\Caster\\game\\%s\\observe\\1", id);
    soe_connect(userinfo);
    T_NOT_NULL(cl = soe_holder(SOE_PLAYERS));
    if (!cl) goto done;
    T_ASSERT(NET_StringToAdr(SOE_WATCHER, 0, &watcher));
    T_ASSERT(NET_CompareAdr(&cl->netchan.remote_address, &watcher));
    T_EQ(soe.seated, SOE_PLAYERS); T_STREQ(cl->name, "Caster");
    T_EQ(soe.oob_count, 1); T_ASSERT(!strncmp(soe.oob, "client_connect", 14));
    soe_connect(userinfo); /* EOS resends the request until answered: still one watcher */
    T_EQ(svs.num_clients, SOE_PLAYERS + 1);
    soe_begin(cl);
    T_EQ(cl->state, cs_spawned);
    T_ASSERT(svs.rejoin.players[SOE_PLAYERS].token != 0); /* from its begin on it holds the seat as a player does */
    T_EQ(soe_holder(1), &svs.clients[1]); /* the 1v1 plays on */
done:
    soe_done(old_ge);
}

/* Without Join In Progress the room stays private: no listing, a watcher's connect is refused with the reason its
 * menu shows (attempt 0, as an EOS connect carries none), and a connect that asks nothing is still dropped. */
TEST(server_observer_eos, a_running_internet_game_without_join_in_progress_stays_closed) {
    struct game_export *old_ge = ge;
    char id[17], userinfo[256];

    soe_game(false);
    T_ASSERT(!SV_ObserveGame(id, sizeof(id)));
    snprintf(userinfo, sizeof(userinfo), "\\name\\Caster\\game\\%016llx\\observe\\1", SOE_GAME);
    soe_connect(userinfo);
    T_EQ(soe.oob_count, 1);
    T_STREQ(soe.oob, "client_reject " BZ_XSTR(BZ_PROTOCOL_VERSION) " 0\nThe host does not let observers join this game.");
    T_NULL(soe_holder(SOE_PLAYERS));
    soe_connect("\\name\\Caster");
    T_EQ(soe.oob_count, 1); T_EQ(svs.num_clients, SOE_PLAYERS);
    soe_done(old_ge);
}
