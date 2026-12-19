/* test_server_lobby_countdown.c — the LAN lobby's start countdown (issue #517). Retail 1.29.2's host Start locks the
 * lobby, then one "Game starting in N" line a second, 5 down to 1, then the map loads. The server runs it: every guest
 * gets the same steps in svc_lobby_setup, slot changes and joins are decided by the server while it runs, a guest that
 * leaves only opens its slot, and the map command is queued once the count is done. The guest here is a real UDP
 * socket on a port the kernel hands out (docs/unit-testing-cookbook.md, "Tests on real UDP sockets"). */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"
#include "test_server_guest.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
extern char test_cbuf_last[256];
extern uint32_t test_cbuf_adds;

#define SLC_MAP "Maps\\Melee\\Test.w3m"
#define SLC_FRAME_MSEC 100 // ms per server frame the tests run; ten frames make one countdown step

static edict_t slc_edicts[4];
static struct game_export slc_ge;
static unsigned short slc_port; // the lobby's UDP port

typedef struct {
    int sock;                   // the guest's UDP socket
    netadr_t adr;               // its address as the server sees it
    struct netchan chan;        // the guest's end of the channel, to read sequenced packets
} slcGuest_t;

static cstring_t slc_theme(cstring_t s) { return s; }

/* A UDP port nothing holds, set as game_port for SV_StartLobby to bind; 0 when none could be had. */
static unsigned short slc_free_game_port(void) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_ANY) };
    socklen_t length = sizeof(addr);
    char text[16];
    int const probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe < 0) return 0;
    if (bind(probe, (struct sockaddr *)&addr, sizeof(addr)) < 0 || getsockname(probe, (struct sockaddr *)&addr, &length) < 0)
        addr.sin_port = 0;
    close(probe);
    snprintf(text, sizeof(text), "%u", (unsigned)ntohs(addr.sin_port));
    if (addr.sin_port) test_client_stubs_set_cvar("game_port", text);
    return ntohs(addr.sin_port);
}

/* A guest socket on a free loopback port, connected to the lobby with the map in hand. */
static bool slc_join(slcGuest_t *g, cstring_t name) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t length = sizeof(addr);
    char userinfo[64];
    memset(g, 0, sizeof(*g));
    g->sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g->sock < 0 || bind(g->sock, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        getsockname(g->sock, (struct sockaddr *)&addr, &length) < 0) return false;
    fcntl(g->sock, F_SETFL, fcntl(g->sock, F_GETFL, 0) | O_NONBLOCK);
    g->adr = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = addr.sin_port };
    g->chan.remote_address = g->adr;
    test_guest_reader(&g->chan);
    snprintf(userinfo, sizeof(userinfo), "\\name\\%s", name);
    SV_DirectConnect(&g->adr, userinfo, 1);
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        if (NET_CompareAdr(&cl->netchan.remote_address, &g->adr)) {
            snprintf(cl->map_ready_path, sizeof(cl->map_ready_path), "%s", SLC_MAP);
            return true;
        }
    }
    return false;
}

static client_t *slc_client(slcGuest_t const *g) {
    FOR_LOOP(i, svs.num_clients) {
        if (svs.clients[i].state >= cs_connected && NET_CompareAdr(&svs.clients[i].netchan.remote_address, &g->adr))
            return &svs.clients[i];
    }
    return NULL;
}

/* Every countdown step the guest's packets carried, in order (a repeated step once), -1 for "starting, no line yet".
 * Out-of-band datagrams (client_connect, client_reject) are skipped; *rejected says whether one was a refusal. */
static uint32_t slc_read_steps(slcGuest_t *g, int *steps, uint32_t max, bool *rejected) {
    uint8_t buf[MAX_MSGLEN];
    char text[MAX_PATHLEN];
    uint32_t count = 0;
    int last = -2, bytes;
    while ((bytes = (int)recv(g->sock, buf, sizeof(buf), 0)) > 0) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)bytes };
        if (bytes >= 4 && *(int32_t *)buf == -1) {
            if (rejected && bytes > 17 && !memcmp(buf + 4, "client_reject", 13)) *rejected = true;
            continue;
        }
        if (!Netchan_Process(&g->chan, &msg)) continue;
        while (msg.readcount < msg.cursize) {
            int const op = MSG_ReadByte(&msg);
            if (op == svc_nop) continue;
            if (op == svc_lobby_chat) { MSG_ReadByte(&msg); MSG_ReadStringN(&msg, text, sizeof(text)); continue; }
            if (op != svc_lobby_setup) break;
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadByte(&msg); MSG_ReadLong(&msg);
            uint32_t const slots = (uint32_t)MSG_ReadByte(&msg);
            MSG_ReadByte(&msg); MSG_ReadLong(&msg);
            bool const starting = MSG_ReadByte(&msg) != 0;
            int const countdown = MSG_ReadByte(&msg);
            int const step = !starting ? -2 : countdown ? countdown : -1;
            if (step != -2 && step != last && count < max) steps[count++] = step;
            last = step;
            MSG_ReadByte(&msg); /* the teams, then the slot table: the countdown is all these tests read */
            FOR_LOOP(i, slots) {
                FOR_LOOP(b, 11) MSG_ReadByte(&msg);
                MSG_ReadStringN(&msg, text, sizeof(text));
            }
        }
    }
    return count;
}

/* Whether the lobby answers a LAN list's "info" query from the guest's socket, through the server's own frame. */
static bool slc_answers_info(slcGuest_t *g) {
    uint8_t buf[MAX_MSGLEN];
    char const query[] = "\xff\xff\xff\xffinfo";
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = htons(slc_port) };
    int bytes;
    while (recv(g->sock, buf, sizeof(buf), 0) > 0) {}
    (void)sendto(g->sock, query, sizeof(query) - 1, 0, (struct sockaddr *)&to, sizeof(to));
    usleep(20000);
    SV_Frame(SLC_FRAME_MSEC);
    usleep(20000);
    while ((bytes = (int)recv(g->sock, buf, sizeof(buf), 0)) > 0) {
        if (bytes > 8 && *(int32_t *)buf == -1 && !memcmp(buf + 4, "info", 4)) return true;
    }
    return false;
}

static void slc_frames(uint32_t msec) {
    for (uint32_t t = 0; t < msec; t += SLC_FRAME_MSEC) test_guests_heard(), SV_Frame(SLC_FRAME_MSEC);
}

static void slc_slot(uint32_t slotnum, lobbySlotType_t type, playerRace_t race, uint32_t team, cstring_t name) {
    lobbySlot_t slot = { .visible = true, .client = MAX_CLIENTS, .map_player = slotnum, .type = type, .race = race,
                         .team = team, .color = slotnum, .difficulty = 1, .handicap = 100 };
    snprintf(slot.name, sizeof(slot.name), "%s", name);
    SV_LobbySetSlot(slotnum, &slot);
}

/* A UDP lobby on a free port: the host in slot 0, two open slots. */
static bool slc_lobby(void) {
    test_client_stubs_clear_cvars();
    NET_Shutdown();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(&slc_ge, 0, sizeof(slc_ge)); memset(slc_edicts, 0, sizeof(slc_edicts));
    slc_ge.max_clients = 4; slc_ge.max_edicts = 4; slc_ge.edict_size = sizeof(edict_t);
    slc_ge.edicts = slc_edicts; slc_ge.num_edicts = 4; slc_ge.GetThemeValue = slc_theme;
    ge = &slc_ge;
    test_cbuf_last[0] = '\0';
    if (!(slc_port = slc_free_game_port())) return false;
    SV_StartLobby(SLC_MAP);
    if (sv.state != ss_lobby) return false;
    SV_LobbySetConfig(2, 3, "Test");
    slc_slot(0, LOBBY_SLOT_HUMAN, kPlayerRaceHuman, 0, "Host");
    slc_slot(1, LOBBY_SLOT_OPEN, kPlayerRaceOrc, 1, "Open");
    slc_slot(2, LOBBY_SLOT_OPEN, kPlayerRaceUndead, 1, "Open");
    return true;
}

static void slc_teardown(slcGuest_t *a, slcGuest_t *b) {
    SV_Shutdown();
    NET_Shutdown();
    if (a && a->sock > 0) close(a->sock);
    if (b && b->sock > 0) close(b->sock);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* Start locks the lobby at once; a second later the first line (5), then one a second down to 1, and a second after
 * the last the map command is queued, the same one the host's Start used to run. Both guests see every step. */
TEST(server_lobby_countdown, every_guest_sees_the_same_steps_and_the_map_starts_after_the_last) {
    slcGuest_t a, b;
    int steps_a[16], steps_b[16];
    int const expected[] = { -1, 5, 4, 3, 2, 1 };

    T_ASSERT(slc_lobby());
    T_ASSERT(slc_join(&a, "Alice"));
    T_ASSERT(slc_join(&b, "Bob"));
    T_ASSERT(SV_LobbyStartCountdown());
    T_ASSERT(svs.lobby.starting);
    T_EQ(svs.lobby.countdown, 0);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC - SLC_FRAME_MSEC);
    T_EQ(svs.lobby.countdown, 0);
    slc_frames(SLC_FRAME_MSEC);
    T_EQ(svs.lobby.countdown, BZ_LOBBY_COUNTDOWN_FROM);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * (BZ_LOBBY_COUNTDOWN_FROM - 1));
    T_EQ(svs.lobby.countdown, 1);
    T_STREQ(test_cbuf_last, "");
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC);
    T_STREQ(test_cbuf_last, "map \"" SLC_MAP "\"\n");
    uint32_t const queued = test_cbuf_adds;
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * 2);
    T_EQ(test_cbuf_adds, queued); /* queued once, however long the map command waits in the buffer */

    usleep(20000);
    T_EQ(slc_read_steps(&a, steps_a, 16, NULL), 6);
    T_EQ(slc_read_steps(&b, steps_b, 16, NULL), 6);
    FOR_LOOP(i, 6) {
        T_EQ(steps_a[i], expected[i]);
        T_EQ(steps_b[i], expected[i]);
    }
    slc_teardown(&a, &b);
}

/* Retail locks name, team, color and handicap at Start, the race popups at the "2" line. */
TEST(server_lobby_countdown, slots_lock_at_start_and_races_at_two) {
    T_ASSERT(slc_lobby());
    T_ASSERT(SV_LobbyStartCountdown());
    slc_slot(1, LOBBY_SLOT_COMPUTER, kPlayerRaceOrc, 1, "Computer");
    T_EQ(svs.lobby.slots[1].type, LOBBY_SLOT_OPEN);
    slc_slot(1, LOBBY_SLOT_OPEN, kPlayerRaceOrc, 0, "Open");
    T_EQ(svs.lobby.slots[1].team, 1);
    slc_slot(1, LOBBY_SLOT_OPEN, kPlayerRaceNightElf, 1, "Open");
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceNightElf);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * (BZ_LOBBY_COUNTDOWN_FROM - BZ_LOBBY_COUNTDOWN_RACE_LOCK + 1));
    T_EQ(svs.lobby.countdown, BZ_LOBBY_COUNTDOWN_RACE_LOCK);
    slc_slot(1, LOBBY_SLOT_OPEN, kPlayerRaceHuman, 1, "Open");
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceNightElf);
    T_ASSERT(!SV_LobbyStartCountdown()); /* a second Start does not restart the count */
    T_EQ(svs.lobby.countdown, BZ_LOBBY_COUNTDOWN_RACE_LOCK);
    slc_teardown(NULL, NULL);
}

/* A guest that leaves mid-count only opens its slot (retail's countdown has no abort); the others still start. */
TEST(server_lobby_countdown, a_guest_leaving_opens_its_slot_and_the_count_goes_on) {
    slcGuest_t a, b;
    int steps[16];

    T_ASSERT(slc_lobby());
    T_ASSERT(slc_join(&a, "Alice"));
    T_ASSERT(slc_join(&b, "Bob"));
    T_ASSERT(SV_LobbyStartCountdown());
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * 2);
    T_EQ(svs.lobby.countdown, BZ_LOBBY_COUNTDOWN_FROM - 1);
    T_NOT_NULL(slc_client(&b));
    SV_DropClient(slc_client(&b));
    T_EQ(svs.lobby.slots[2].type, LOBBY_SLOT_OPEN);
    T_ASSERT(!svs.lobby.slots[2].occupied);
    T_ASSERT(svs.lobby.starting);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * BZ_LOBBY_COUNTDOWN_FROM);
    T_STREQ(test_cbuf_last, "map \"" SLC_MAP "\"\n");
    usleep(20000);
    T_EQ(slc_read_steps(&a, steps, 16, NULL), 6);
    slc_teardown(&a, &b);
}

/* Nobody joins a game that is starting: the connect is refused with a reason, and LAN queries go unanswered so the
 * game leaves the joiners' lists, as retail's does at Start. */
TEST(server_lobby_countdown, joins_are_refused_while_it_counts) {
    slcGuest_t a, late;
    bool rejected = false;
    int steps[16];

    T_ASSERT(slc_lobby());
    T_ASSERT(slc_join(&a, "Alice"));
    T_ASSERT(SV_LobbyStartCountdown());
    uint32_t const clients = svs.num_clients;
    T_ASSERT(!slc_join(&late, "Late"));
    T_EQ(svs.num_clients, clients);
    usleep(20000);
    slc_read_steps(&late, steps, 16, &rejected);
    T_ASSERT(rejected);
    T_ASSERT(!slc_answers_info(&a));
    slc_teardown(&a, &late);
}

/* Start waits for every joined player's copy of the map, as the old immediate start did. */
TEST(server_lobby_countdown, start_waits_for_every_players_map) {
    slcGuest_t a;

    T_ASSERT(slc_lobby());
    T_ASSERT(slc_join(&a, "Alice"));
    T_ASSERT(slc_answers_info(&a));
    slc_client(&a)->map_ready_path[0] = '\0';
    T_ASSERT(!SV_LobbyStartCountdown());
    T_ASSERT(!svs.lobby.starting);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * (BZ_LOBBY_COUNTDOWN_FROM + 2));
    T_STREQ(test_cbuf_last, "");
    slc_teardown(&a, NULL);
}

/* The host leaving ends the lobby (docs/architecture/network.md, "Leaving a LAN lobby"): no map starts after it. */
TEST(server_lobby_countdown, the_host_leaving_cancels_the_start) {
    T_ASSERT(slc_lobby());
    T_ASSERT(SV_LobbyStartCountdown());
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * 2);
    SV_Shutdown();
    T_ASSERT(!svs.lobby.starting);
    slc_frames(BZ_LOBBY_COUNTDOWN_STEP_MSEC * (BZ_LOBBY_COUNTDOWN_FROM + 2));
    T_STREQ(test_cbuf_last, "");
    slc_teardown(NULL, NULL);
}
