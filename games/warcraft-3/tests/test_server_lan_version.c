/* test_server_lan_version.c — a LAN host and a guest whose program is of another version (issue #3457,
 * docs/architecture/lan-versions.md). The host's list reply names its version and network protocol, and a connect of
 * another protocol gets a refusal with the reason at once. The host used to drop it with a line in its own log, so the
 * guest read "You were disconnected from the game." after ten seconds and neither side knew why. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "common/update.h"
#include "server/server.h"

#define SLV_OLD (BZ_PROTOCOL_VERSION - 3) // the protocol of a release some versions back
#define SLV_NEW (BZ_PROTOCOL_VERSION + 1) // the protocol of a release to come

static struct {
    char answer[512]; /* the host's last out-of-band text for a guest */
    uint32_t answers;
    netadr_t to;
    uint8_t heard[16384]; /* what the host's own client was sent since slv_begin, the lobby's lines among it */
    uint32_t heard_size;
} slv;
static struct game_export slv_ge; /* SV_AllocClientSlot asks it how many connections there may be */

/* Keeps what the host's server sends, to its own client and out of band to a guest; nothing leaves the program. */
static void slv_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    if (netsrc != NS_SERVER || length < 4) return;
    if (to.type == NA_LOOPBACK) {
        uint32_t const size = MIN((uint32_t)length, (uint32_t)sizeof(slv.heard) - slv.heard_size);
        memcpy(slv.heard + slv.heard_size, data, size), slv.heard_size += size;
    } else if (to.type == NA_IP && !memcmp(data, "\xff\xff\xff\xff", 4)) {
        snprintf(slv.answer, sizeof(slv.answer), "%.*s", length - 4, (char const *)data + 4);
        slv.answers++, slv.to = to;
    }
}

static netadr_t slv_guest(uint8_t last) { return (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, last }, .port = 6112 }; }

/* A lobby of two rows, as Create opens it: its host on loopback in the first, the second Open. */
static void slv_begin(void) {
    static uint64_t session;
    memset(&slv, 0, sizeof(slv));
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    slv_ge = (struct game_export){ .max_clients = MAX_CLIENTS }, ge = &slv_ge;
    sv.state = ss_lobby;
    svs.realtime = 1000, svs.lan_session = ++session; /* each lobby has its own */
    svs.lobby.active = true, svs.lobby.slot_count = 2, svs.lobby.local_slot = MAX_PLAYERS;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\(2)TwinRivers.w3m");
    svs.lobby.slots[0] = (lobbySlot_t){ .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .name = "Host" };
    svs.lobby.slots[1] = (lobbySlot_t){ .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = 1, .client = MAX_CLIENTS };
    svs.num_clients = 1;
    svs.clients[0] = (client_t){ .state = cs_connected, .name = "Host" };
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&svs.clients[0].netchan.message, svs.clients[0].netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(slv_hook);
}
static void slv_end(void) {
    NET_SetPacketHook(NULL);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* The connect request of a guest that speaks `protocol`, as every release since 0.14.0 sends it. */
static void slv_connect(uint8_t last, int protocol, cstring_t name) {
    uint8_t buf[256];
    int const n = snprintf((char *)buf + 4, sizeof(buf) - 4, "connect %d 77\n\\name\\%s", protocol, name);
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = 4 + (uint32_t)n };
    netadr_t const from = slv_guest(last);
    memset(buf, 0xff, 4);
    SV_ConnectionlessPacket(&from, &msg);
}

/* How many lobby lines with `text` the host's own client was sent. */
static uint32_t slv_told(cstring_t text) {
    size_t const len = strlen(text);
    uint32_t count = 0;
    for (uint32_t i = 0; i + len <= slv.heard_size; i++) count += !memcmp(slv.heard + i, text, len);
    return count;
}

TEST(server_lan_version, the_reply_names_the_version_and_the_protocol) {
    char info[1024], want[96];

    slv_begin();
    SV_LanInfoText(info, sizeof(info));
    snprintf(want, sizeof(want), "\\version\\%s\\protocol\\%d", BZ_VERSION, BZ_PROTOCOL_VERSION);
    T_NOT_NULL(strstr(info, want));
    sv.state = ss_game, svs.lobby.active = false; /* a running game that takes watchers or a rejoin names them, too */
    SV_LanInfoText(info, sizeof(info));
    T_NOT_NULL(strstr(info, want));
    slv_end();
}

/* The refusal names the guest's own protocol and attempt: a release reads no other one (CL_ConnectionlessPacket), and
 * the form has been the same since 0.14.0, so the older ones show the reason, too. */
TEST(server_lan_version, a_guest_of_another_version_is_told_why_at_once) {
    char want[64];
    netadr_t const guest = slv_guest(20);

    slv_begin();
    slv_connect(20, SLV_OLD, "Anna");
    T_EQ(slv.answers, 1u);
    T_ASSERT(NET_CompareAdr(&slv.to, &guest));
    snprintf(want, sizeof(want), "client_reject %d 77\n", SLV_OLD);
    T_ASSERT(!strncmp(slv.answer, want, strlen(want)));
    T_NOT_NULL(strstr(slv.answer, "Open Work Work " BZ_VERSION));
    T_NOT_NULL(strstr(slv.answer, "Update your game"));
    T_EQ(svs.num_clients, 1u); /* it takes no seat */

    slv_connect(21, SLV_NEW, "Ben");
    T_EQ(slv.answers, 2u);
    snprintf(want, sizeof(want), "client_reject %d 77\n", SLV_NEW);
    T_ASSERT(!strncmp(slv.answer, want, strlen(want)));
    T_NOT_NULL(strstr(slv.answer, "The host has to update"));
    T_EQ(svs.num_clients, 1u);
    slv_end();
}

/* Those who wait in the lobby hear it once for each guest, although a guest asks again every second. */
TEST(server_lan_version, the_lobby_hears_who_could_not_join) {
    slv_begin();
    FOR_LOOP(i, 10) svs.realtime += 1000, slv_connect(20, SLV_OLD, "Anna");
    T_EQ(slv.answers, 10u); /* each request is answered: one answer may be lost */
    T_EQ(slv_told("Anna could not join with an older version of the game."), 1u);
    slv_connect(21, SLV_NEW, "Ben");
    T_EQ(slv_told("Ben could not join with a newer version of the game."), 1u);
    svs.realtime += 60000; /* a minute later Anna tries again */
    slv_connect(20, SLV_OLD, "Anna");
    T_EQ(slv_told("Anna could not join with an older version of the game."), 2u);
    slv_end();
}

/* Whoever floods the host with requests from many addresses does not fill the lobby's chat. */
TEST(server_lan_version, the_lobby_hears_of_a_few_at_a_time) {
    slv_begin();
    FOR_LOOP(i, 200) slv_connect((uint8_t)(20 + i), SLV_OLD, "Flood");
    T_EQ(slv.answers, 200u);
    T_EQ(slv_told("Flood could not join"), 8u);
    slv_end();
}

/* A guest of the same protocol joins as before, whatever its release is called. */
TEST(server_lan_version, the_same_protocol_is_not_refused) {
    slv_begin();
    slv_connect(20, BZ_PROTOCOL_VERSION, "Cleo");
    T_ASSERT(!strncmp(slv.answer, "client_connect ", 15));
    T_EQ(slv_told("could not join"), 0u);
    T_EQ(svs.num_clients, 2u);
    T_STREQ(svs.lobby.slots[1].name, "Cleo");
    slv_end();
}

/* A host without a free connection left wrote that in its own log alone, too. */
TEST(server_lan_version, a_full_host_says_so) {
    slv_begin();
    slv_ge.max_clients = 1;
    slv_connect(20, BZ_PROTOCOL_VERSION, "Cleo");
    T_EQ(slv.answers, 1u);
    T_NOT_NULL(strstr(slv.answer, "\nThe game is full."));
    slv_end();
}
