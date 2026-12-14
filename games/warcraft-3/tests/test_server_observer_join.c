/* test_server_observer_join.c — joining a running LAN game as an observer (issue #557, beyond 1.29.2, which seats
 * observers only in the lobby). The game says whether the host's Join In Progress lets someone watch and which map
 * players play nothing (ge->ObserverSeat; game/tests/t_observer_join.c tests the game's side); the server never hands
 * one number to two people, lists the game with "observe" while it takes one, and refuses with the reason the
 * client's menu shows. The guests are real UDP sockets on ports the kernel hands out. */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

unsigned short bind_server_socket(void);
void test_client_stubs_clear_cvars(void);

#define SOJ_GAME 0xabcull // the running game's id, as its LAN reply and a join's userinfo write it
#define SOJ_PLAYERS 2     // map players 0 and 1 play; the game takes observers from 2 on

static edict_t soj_edicts[8];
static struct game_export soj_ge;
static bool soj_allowed;              // the host checked Join In Progress
static uint32_t soj_seated = MAX_PLAYERS; // the map player the game last seated an observer on
static char soj_name[32];             // and its name

static bool soj_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) {
    if (delay) *delay = 0;
    if (!soj_allowed || player < SOJ_PLAYERS) return false;
    if (name) soj_seated = player, snprintf(soj_name, sizeof(soj_name), "%s", name);
    return true;
}

/* A running LAN game: the host on loopback (player 0) and one LAN guest (player 1, with its rejoin token). */
static void soj_game(bool allowed) {
    test_client_stubs_clear_cvars();
    NET_Shutdown();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(&soj_ge, 0, sizeof(soj_ge));
    soj_ge.max_clients = 8; soj_ge.max_edicts = 8; soj_ge.edict_size = sizeof(edict_t);
    soj_ge.edicts = soj_edicts; soj_ge.num_edicts = 8; soj_ge.ObserverSeat = soj_observer_seat;
    ge = &soj_ge;
    soj_allowed = allowed, soj_seated = MAX_PLAYERS, soj_name[0] = '\0';
    SV_RejoinReset(false);
    sv.state = ss_game, svs.rejoin.game = SOJ_GAME, svs.num_clients = SOJ_PLAYERS;
    FOR_LOOP(i, SOJ_PLAYERS) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = i, cl->lobby_slot = i;
        cl->netchan.remote_address = i ? (netadr_t){ .type = NA_IP, .ip = { 10, 0, 0, 2 }, .port = htons(6112) }
                                       : (netadr_t){ .type = NA_LOOPBACK };
    }
    svs.rejoin.players[1].token = 0x77, svs.rejoin.players[1].client = 1;
}

/* A guest socket on a free loopback port; its address as the server sees it. */
static int soj_guest(netadr_t *adr) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t length = sizeof(addr);
    int const sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        getsockname(sock, (struct sockaddr *)&addr, &length) < 0) return -1;
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    *adr = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = addr.sin_port };
    return sock;
}

/* The text of the first out-of-band reply the guest got ("client_connect ..." or "client_reject ...\nreason"). */
static bool soj_reply(int sock, char *out, size_t size) {
    uint8_t buf[512];
    FOR_LOOP(i, 50) {
        int const bytes = (int)recv(sock, buf, sizeof(buf) - 1, 0);
        if (bytes > 4 && *(int32_t *)buf == -1) {
            buf[bytes] = '\0';
            snprintf(out, size, "%s", (char const *)buf + 4);
            return true;
        }
        usleep(2000);
    }
    return false;
}

static void soj_connect(netadr_t const *adr, cstring_t game, uint32_t attempt) {
    char userinfo[96];
    snprintf(userinfo, sizeof(userinfo), "\\name\\Watcher\\game\\%s\\observe\\1", game);
    SV_DirectConnect(adr, userinfo, attempt);
}

static client_t *soj_client(netadr_t const *adr) { return SV_FindClientByAddr(adr); }

static void soj_teardown(int a, int b) {
    if (a >= 0) close(a);
    if (b >= 0) close(b);
    NET_Shutdown();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* With Join In Progress the running game says "observe" in its LAN reply, and a connect that asks to watch gets the
 * first map player no one plays, named as it asked, and the ordinary client_connect for this attempt. A second one
 * does not get the number the first one holds. */
TEST(server_observer_join, an_allowed_observer_gets_a_free_map_player) {
    char text[512], expect[64];
    netadr_t a, b;
    int sa, sb;

    soj_game(true);
    T_ASSERT(bind_server_socket());
    sa = soj_guest(&a), sb = soj_guest(&b);
    T_ASSERT(sa >= 0 && sb >= 0);
    SV_LanInfoText(text, sizeof(text));
    T_NOT_NULL(strstr(text, "\\game\\0000000000000abc\\away\\0\\observe\\1"));
    soj_connect(&a, "0000000000000abc", 7);
    T_NOT_NULL(soj_client(&a));
    T_EQ(soj_client(&a)->playernum, SOJ_PLAYERS); T_EQ(soj_client(&a)->state, cs_connected);
    T_EQ(soj_client(&a)->lobby_slot, MAX_PLAYERS);
    T_EQ(soj_seated, SOJ_PLAYERS); T_STREQ(soj_name, "Watcher");
    T_ASSERT(soj_reply(sa, text, sizeof(text)));
    snprintf(expect, sizeof(expect), "client_connect %d 7", BZ_PROTOCOL_VERSION);
    T_STREQ(text, expect);
    soj_connect(&b, "0000000000000abc", 9);
    T_NOT_NULL(soj_client(&b));
    T_EQ(soj_client(&b)->playernum, SOJ_PLAYERS + 1);
    soj_teardown(sa, sb);
}

/* A map player a LAN player was given a token for stays its own, held or given up, and is never offered. */
TEST(server_observer_join, a_number_with_a_rejoin_token_is_not_offered) {
    soj_game(true);
    svs.rejoin.players[SOJ_PLAYERS].token = 0x99, svs.rejoin.players[SOJ_PLAYERS].gone = true;
    T_EQ(SV_ObserverNumber(), SOJ_PLAYERS + 1);
    soj_teardown(-1, -1);
}

/* Without Join In Progress the game is not listed to strangers and a connect that asks to watch is refused with the
 * host's reason, which the client's menu shows; a connect for another game hears that this one ended. Neither takes
 * a connection. */
TEST(server_observer_join, without_join_in_progress_an_observer_is_refused) {
    char text[512];
    netadr_t a;
    int sa;

    soj_game(false);
    T_ASSERT(bind_server_socket());
    sa = soj_guest(&a);
    T_ASSERT(sa >= 0);
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(!strstr(text, "\\observe\\"));
    soj_connect(&a, "0000000000000abc", 7);
    T_ASSERT(!soj_client(&a)); T_EQ(svs.num_clients, SOJ_PLAYERS); T_EQ(soj_seated, MAX_PLAYERS);
    T_ASSERT(soj_reply(sa, text, sizeof(text)));
    T_NOT_NULL(strstr(text, "client_reject"));
    T_NOT_NULL(strstr(text, "\nThe host does not let observers join this game."));
    soj_allowed = true;
    soj_connect(&a, "0000000000000def", 8);
    T_ASSERT(!soj_client(&a)); T_EQ(soj_seated, MAX_PLAYERS);
    T_ASSERT(soj_reply(sa, text, sizeof(text)));
    T_NOT_NULL(strstr(text, "\nThis game has ended."));
    soj_teardown(sa, -1);
}
