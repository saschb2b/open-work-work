/* test_server_lobby_picks.c — each player sets its own lobby slot (issue #572). Retail 1.29.2 lets a LAN guest pick its
 * own race, team, colour and handicap, shows the pick to everyone at once, and refuses a colour another player holds
 * and what the map fixes. The host's game says per slot what may be picked (SV_LobbySetPicks, lobby_picks); a guest's
 * lobby_pick arrives as a clc_stringcmd through the server's own parser, and the other guest reads the result from a
 * real UDP socket (docs/unit-testing-cookbook.md, "Tests on real UDP sockets"). */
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

#define SLP_MAP "Maps\\Melee\\Test.w3m"
#define SLP_ALL (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP) // a melee map's slot

static edict_t slp_edicts[4];
static struct game_export slp_ge;

typedef struct {
    int sock;            // the guest's UDP socket
    netadr_t adr;        // its address as the server sees it
    struct netchan chan; // the guest's end of the channel, to read sequenced packets
} slpGuest_t;

static cstring_t slp_theme(cstring_t s) { return s; }

/* A UDP lobby on a port the kernel hands out: the host in slot 0, then three open slots of a four-player melee map. */
static bool slp_lobby(void) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_ANY) };
    socklen_t length = sizeof(addr);
    char port[16];
    int const probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    test_client_stubs_clear_cvars();
    NET_Shutdown();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(&slp_ge, 0, sizeof(slp_ge)); memset(slp_edicts, 0, sizeof(slp_edicts));
    slp_ge.max_clients = 4; slp_ge.max_edicts = 4; slp_ge.edict_size = sizeof(edict_t);
    slp_ge.edicts = slp_edicts; slp_ge.num_edicts = 4; slp_ge.GetThemeValue = slp_theme;
    ge = &slp_ge;
    if (probe < 0 || bind(probe, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        getsockname(probe, (struct sockaddr *)&addr, &length) < 0) return false;
    close(probe);
    snprintf(port, sizeof(port), "%u", (unsigned)ntohs(addr.sin_port));
    test_client_stubs_set_cvar("game_port", port);
    SV_StartLobby(SLP_MAP);
    if (sv.state != ss_lobby) return false;
    SV_LobbySetConfig(2, 4, "Test");
    FOR_LOOP(i, 4) {
        lobbySlot_t slot = { .visible = true, .client = MAX_CLIENTS, .map_player = i, .type = i ? LOBBY_SLOT_OPEN :
                             LOBBY_SLOT_HUMAN, .team = i, .color = i, .difficulty = 1, .handicap = 100 };
        snprintf(slot.name, sizeof(slot.name), "%s", i ? "Open" : "Host");
        SV_LobbySetSlot(i, &slot);
    }
    return true;
}

/* A guest on a free loopback port, joined to the lobby; its slot is the first open one. */
static client_t *slp_join(slpGuest_t *g, cstring_t name) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t length = sizeof(addr);
    char userinfo[64];
    memset(g, 0, sizeof(*g));
    g->sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g->sock < 0 || bind(g->sock, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        getsockname(g->sock, (struct sockaddr *)&addr, &length) < 0) return NULL;
    fcntl(g->sock, F_SETFL, fcntl(g->sock, F_GETFL, 0) | O_NONBLOCK);
    g->adr = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = addr.sin_port };
    g->chan.remote_address = g->adr;
    test_guest_reader(&g->chan);
    snprintf(userinfo, sizeof(userinfo), "\\name\\%s", name);
    SV_DirectConnect(&g->adr, userinfo, 1);
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        if (cl->state < cs_connected || !NET_CompareAdr(&cl->netchan.remote_address, &g->adr)) continue;
        snprintf(cl->map_ready_path, sizeof(cl->map_ready_path), "%s", SLP_MAP); /* has the map: Start may run */
        return cl;
    }
    return NULL;
}

/* The guest's command, through the server's own client-message parser, as a clc_stringcmd arrives. */
static void slp_command(client_t *cl, cstring_t text) {
    uint8_t data[256];
    sizeBuf_t msg;
    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteByte(&msg, clc_stringcmd);
    MSG_WriteString(&msg, text);
    SV_ParseClientMessage(&msg, cl);
}

/* The slot `slotnum` and the lobby's team count as the last svc_lobby_setup the guest got says; false without one. */
static bool slp_read_slot(slpGuest_t *g, uint32_t slotnum, lobbySlot_t *out, uint32_t *teams) {
    uint8_t buf[MAX_MSGLEN];
    char text[MAX_PATHLEN];
    bool found = false;
    int bytes;
    test_guests_heard();
    SV_Frame(100);
    usleep(20000);
    while ((bytes = (int)recv(g->sock, buf, sizeof(buf), 0)) > 0) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)bytes };
        if ((bytes >= 4 && *(int32_t *)buf == -1) || !Netchan_Process(&g->chan, &msg)) continue;
        while (msg.readcount < msg.cursize) {
            int const op = MSG_ReadByte(&msg);
            if (op == svc_nop) continue;
            if (op == svc_lobby_chat) { MSG_ReadByte(&msg); MSG_ReadStringN(&msg, text, sizeof(text)); continue; }
            if (op != svc_lobby_setup) break;
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadByte(&msg);
            MSG_ReadLong(&msg); /* the lobby's game options */
            uint32_t const count = (uint32_t)MSG_ReadByte(&msg);
            MSG_ReadByte(&msg); MSG_ReadLong(&msg); MSG_ReadByte(&msg); MSG_ReadByte(&msg);
            *teams = (uint32_t)MSG_ReadByte(&msg);
            FOR_LOOP(i, count) {
                lobbySlot_t slot = { 0 };
                slot.visible = MSG_ReadByte(&msg) != 0;
                slot.occupied = MSG_ReadByte(&msg) != 0;
                slot.client = (uint32_t)MSG_ReadByte(&msg);
                slot.map_player = (uint32_t)MSG_ReadByte(&msg);
                slot.type = (lobbySlotType_t)MSG_ReadByte(&msg);
                slot.race = (playerRace_t)MSG_ReadByte(&msg);
                slot.team = (uint32_t)MSG_ReadByte(&msg);
                slot.color = (uint32_t)MSG_ReadByte(&msg);
                slot.difficulty = (uint32_t)MSG_ReadByte(&msg);
                slot.handicap = (uint32_t)MSG_ReadByte(&msg);
                slot.picks = (uint32_t)MSG_ReadByte(&msg);
                MSG_ReadStringN(&msg, slot.name, sizeof(slot.name));
                if (i == slotnum) *out = slot, found = true;
            }
        }
    }
    return found;
}

static void slp_teardown(slpGuest_t *a, slpGuest_t *b) {
    SV_Shutdown();
    NET_Shutdown();
    if (a && a->sock > 0) close(a->sock);
    if (b && b->sock > 0) close(b->sock);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* A guest picks Orc, the host's team, a free colour and 50%; the server publishes it and the other guest sees it. */
TEST(server_lobby_picks, a_guest_sets_its_own_slot_and_every_player_sees_it) {
    uint32_t const picks[] = { SLP_ALL, SLP_ALL, SLP_ALL, SLP_ALL };
    slpGuest_t a, b;
    lobbySlot_t seen = { 0 };
    uint32_t teams = 0;
    client_t *alice;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    T_NOT_NULL(slp_join(&b, "Bob"));
    T_EQ(alice ? alice->lobby_slot : 0, 1);
    SV_LobbySetPicks(4, picks, 4);
    slp_command(alice, "lobby_pick 2 0 5 50");
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceOrc);
    T_EQ(svs.lobby.slots[1].team, 0);
    T_EQ(svs.lobby.slots[1].color, 5);
    T_EQ(svs.lobby.slots[1].handicap, 50);
    T_ASSERT(slp_read_slot(&b, 1, &seen, &teams));
    T_EQ(seen.race, kPlayerRaceOrc);
    T_EQ(seen.team, 0);
    T_EQ(seen.color, 5);
    T_EQ(seen.handicap, 50);
    T_EQ(seen.picks, SLP_ALL);
    T_EQ(teams, 4);
    T_STREQ(seen.name, "Alice");
    slp_teardown(&a, &b);
}

/* What the host's game fixes, a colour another player holds, a team the lobby lacks and a pick past the countdown's
 * race lock are refused and leave the slot as it was; an open slot's colour is free, and nobody picks for another. */
TEST(server_lobby_picks, forbidden_picks_are_refused) {
    uint32_t const fixed[] = { SLP_ALL, LOBBY_PICK_TEAM, SLP_ALL, SLP_ALL }; /* slot 1: the map fixes all but team */
    slpGuest_t a, b;
    client_t *alice, *bob;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    T_NOT_NULL(bob = slp_join(&b, "Bob"));
    slp_command(alice, "lobby_pick 2 1 1 100"); /* before the host said what may be picked: nothing */
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceNone);
    SV_LobbySetPicks(3, fixed, 4);
    slp_command(alice, "lobby_pick 2 1 1 100");
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceNone);
    slp_command(alice, "lobby_pick 0 2 1 100");
    T_EQ(svs.lobby.slots[1].team, 2);
    slp_command(alice, "lobby_pick 0 3 1 100"); /* three teams: 0, 1, 2 */
    T_EQ(svs.lobby.slots[1].team, 2);
    slp_command(alice, "lobby_pick 0 2 1 50");
    T_EQ(svs.lobby.slots[1].handicap, 100);
    SV_LobbySetSlot(1, &svs.lobby.slots[1]); /* the host republishing the slot keeps what its player may pick */
    T_EQ(svs.lobby.slots[1].picks, LOBBY_PICK_TEAM);

    slp_command(bob, "lobby_pick 0 2 1 100"); /* Alice's colour */
    T_EQ(svs.lobby.slots[2].color, 2);
    slp_command(bob, "lobby_pick 0 2 0 100"); /* the host's */
    T_EQ(svs.lobby.slots[2].color, 2);
    slp_command(bob, "lobby_pick 0 2 3 100"); /* an open slot's: nobody plays it */
    T_EQ(svs.lobby.slots[2].color, 3);
    slp_command(bob, "lobby_pick 0 2 24 100"); /* past the 24 player colours */
    T_EQ(svs.lobby.slots[2].color, 3);
    slp_command(bob, "lobby_pick 9 2 3 100"); /* no such race */
    T_EQ(svs.lobby.slots[2].race, kPlayerRaceNone);
    T_EQ(svs.lobby.slots[1].team, 2); /* Bob's picks never touched Alice's slot */
    T_EQ(svs.lobby.slots[1].color, 1);

    T_ASSERT(SV_LobbyStartCountdown());
    slp_command(bob, "lobby_pick 0 1 3 100"); /* the team locks at Start */
    T_EQ(svs.lobby.slots[2].team, 2);
    slp_command(bob, "lobby_pick 3 2 3 100"); /* the race until the "2" line */
    T_EQ(svs.lobby.slots[2].race, kPlayerRaceUndead);
    slp_teardown(&a, &b);
}

/* Observers (issue #556): a guest takes the observers' team where the host's game offers it (LOBBY_PICK_OBSERVE) and
 * gives up its colour while it watches; back on a team it needs a colour nobody plays. */
TEST(server_lobby_picks, a_guest_watches_where_the_host_lets_it) {
    uint32_t const picks[] = { SLP_ALL, SLP_ALL | LOBBY_PICK_OBSERVE, SLP_ALL, SLP_ALL };
    slpGuest_t a, b;
    client_t *alice, *bob;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    T_NOT_NULL(bob = slp_join(&b, "Bob"));
    SV_LobbySetPicks(4, picks, 4);
    slp_command(bob, "lobby_pick 0 255 2 100"); /* Bob's slot offers no observing */
    T_EQ(svs.lobby.slots[2].team, 2);
    slp_command(alice, "lobby_pick 0 255 1 100");
    T_EQ(svs.lobby.slots[1].team, LOBBY_TEAM_OBSERVER);
    slp_command(bob, "lobby_pick 0 2 1 100"); /* Alice's colour, which nobody plays while she watches */
    T_EQ(svs.lobby.slots[2].color, 1);
    slp_command(alice, "lobby_pick 0 0 1 100"); /* back on a team in Bob's colour */
    T_EQ(svs.lobby.slots[1].team, LOBBY_TEAM_OBSERVER);
    slp_command(alice, "lobby_pick 0 0 4 100");
    T_EQ(svs.lobby.slots[1].team, 0);
    T_EQ(svs.lobby.slots[1].color, 4);
    slp_teardown(&a, &b);
}

/* The game starts with an observer on its own map player: the map's row of a player who chose to watch, or a player
 * the map does not use for an observer row. Neither spawns anything (type none, in no team); the game reads
 * lobbyObserver, and the client plays the slot's map player. */
TEST(server_lobby_picks, the_lobby_seats_observers_on_their_map_players) {
    uint32_t const picks[] = { SLP_ALL, SLP_ALL | LOBBY_PICK_OBSERVE, 0, SLP_ALL };
    mapInfo_t info = { 0 };
    slpGuest_t a, b;
    client_t *alice, *bob;
    lobbySlot_t row;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    T_NOT_NULL(bob = slp_join(&b, "Bob"));
    row = svs.lobby.slots[2], row.map_player = 5, row.team = LOBBY_TEAM_OBSERVER; /* the host's observer row */
    SV_LobbySetSlot(2, &row);
    SV_LobbySetPicks(4, picks, 4);
    slp_command(alice, "lobby_pick 0 255 1 100");
    FOR_LOOP(i, 4) info.players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    SV_ApplyLobbySettings(&info);
    T_ASSERT(!info.players[0].lobbyObserver && info.players[0].playerType == kPlayerTypeHuman);
    T_ASSERT(info.players[1].lobbyObserver && info.players[1].playerType == kPlayerTypeNone);
    T_STREQ(info.players[1].playerName, "Alice");
    T_ASSERT(info.players[5].lobbyObserver && info.players[5].playerType == kPlayerTypeNone);
    T_STREQ(info.players[5].playerName, "Bob");
    T_ASSERT(!info.players[3].lobbyObserver); /* an open row watches nothing */
    T_EQ(bob ? bob->playernum : 0, 5);
    FOR_LOOP(i, MAX_PLAYERS) SAFE_DELETE(info.players[i].playerName, MemFree);
    slp_teardown(&a, &b);
}

/* Drains queued packets on a guest's UDP socket and returns whether the server sent svc_disconnect. */
static bool slp_got_disconnect(slpGuest_t *g) {
    uint8_t buf[MAX_MSGLEN];
    char text[MAX_PATHLEN];
    int bytes;

    usleep(20000);
    while ((bytes = (int)recv(g->sock, buf, sizeof(buf), 0)) > 0) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)bytes };
        if ((bytes >= 4 && *(int32_t *)buf == -1) || !Netchan_Process(&g->chan, &msg)) continue;
        while (msg.readcount < msg.cursize) {
            int const op = MSG_ReadByte(&msg);
            if (op == svc_disconnect) return true;
            if (op == svc_nop) continue;
            if (op != svc_lobby_setup) break;
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadStringN(&msg, text, sizeof(text));
            MSG_ReadByte(&msg);
            MSG_ReadLong(&msg);
            uint32_t const count = (uint32_t)MSG_ReadByte(&msg);
            MSG_ReadByte(&msg); MSG_ReadLong(&msg); MSG_ReadByte(&msg); MSG_ReadByte(&msg); MSG_ReadByte(&msg);
            FOR_LOOP(i, count) {
                FOR_LOOP(b, 11) MSG_ReadByte(&msg);
                MSG_ReadStringN(&msg, text, sizeof(text));
            }
        }
    }
    return false;
}

/* Issue #2817: overwriting a joined guest's slot with Computer, Open or Closed drops the guest with svc_disconnect
 * instead of leaving them connected with lobby_slot == MAX_PLAYERS, and updates remaining clients cleanly. */
TEST(server_lobby_kick, overwriting_guest_slot_with_computer_open_or_closed_kicks_them) {
    slpGuest_t a, b, c, d;
    client_t *alice, *bob, *charlie, *dave;
    lobbySlot_t slot, seen = { 0 };
    uint32_t teams = 0;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    T_NOT_NULL(bob = slp_join(&b, "Bob"));
    T_NOT_NULL(charlie = slp_join(&c, "Charlie"));
    T_EQ(alice->lobby_slot, 1); T_EQ(bob->lobby_slot, 2); T_EQ(charlie->lobby_slot, 3);
    T_ASSERT(slp_read_slot(&a, 1, &seen, &teams)); /* drain initial setup so only post-kick packets remain */
    T_ASSERT(slp_read_slot(&b, 1, &seen, &teams));
    T_ASSERT(slp_read_slot(&c, 1, &seen, &teams));

    /* 1. Occupied guest -> Computer (Insane). */
    slot = svs.lobby.slots[1], slot.type = LOBBY_SLOT_COMPUTER, slot.difficulty = 2, slot.name[0] = '\0';
    SV_LobbySetSlot(1, &slot);
    SV_LobbyBroadcastSetup();
    T_EQ(alice->state, cs_zombie);
    T_EQ(alice->lobby_slot, MAX_PLAYERS); T_EQ(alice->playernum, MAX_PLAYERS);
    T_ASSERT(slp_got_disconnect(&a));
    T_EQ(svs.lobby.slots[1].type, LOBBY_SLOT_COMPUTER);
    T_EQ(svs.lobby.slots[1].difficulty, 2);
    T_ASSERT(!svs.lobby.slots[1].occupied && svs.lobby.slots[1].client == MAX_CLIENTS);
    T_EQ(bob->state, cs_connected); T_EQ(charlie->state, cs_connected);
    T_ASSERT(slp_read_slot(&b, 1, &seen, &teams));
    T_EQ(seen.type, LOBBY_SLOT_COMPUTER); T_ASSERT(!seen.occupied && seen.client == 255);

    /* 2. Occupied guest -> Open, then a new guest takes the reopened slot. */
    slot = svs.lobby.slots[2], slot.type = LOBBY_SLOT_OPEN, slot.name[0] = '\0';
    SV_LobbySetSlot(2, &slot);
    SV_LobbyBroadcastSetup();
    T_EQ(bob->state, cs_zombie); T_EQ(bob->lobby_slot, MAX_PLAYERS);
    T_ASSERT(slp_got_disconnect(&b));
    T_EQ(svs.lobby.slots[2].type, LOBBY_SLOT_OPEN);
    T_ASSERT(!svs.lobby.slots[2].occupied && svs.lobby.slots[2].client == MAX_CLIENTS);
    T_ASSERT(slp_read_slot(&c, 2, &seen, &teams));
    T_EQ(seen.type, LOBBY_SLOT_OPEN); T_ASSERT(!seen.occupied);
    svs.realtime += BZ_CLIENT_ZOMBIE_MSEC;
    SV_ReapZombieClients();
    T_NOT_NULL(dave = slp_join(&d, "Dave"));
    if (dave) {
        T_EQ(dave->lobby_slot, 2);
        T_ASSERT(slp_read_slot(&d, 2, &seen, &teams));
    }

    /* 3. Occupied guest -> Closed, and kicking a guest still downloading the map clears sv_lobby_waiting. */
    slot = svs.lobby.slots[3], slot.type = LOBBY_SLOT_CLOSED, slot.name[0] = '\0';
    SV_LobbySetSlot(3, &slot);
    SV_LobbyBroadcastSetup();
    T_EQ(charlie->state, cs_zombie); T_EQ(charlie->lobby_slot, MAX_PLAYERS);
    T_ASSERT(slp_got_disconnect(&c));
    T_EQ(svs.lobby.slots[3].type, LOBBY_SLOT_CLOSED);
    if (dave) {
        T_ASSERT(slp_read_slot(&d, 3, &seen, &teams));
        T_EQ(seen.type, LOBBY_SLOT_CLOSED); T_ASSERT(!seen.occupied);
        dave->map_ready_path[0] = '\0';
        SV_LobbyUpdateWaiting();
        T_STREQ(Cvar_String("sv_lobby_waiting", "0"), "1");
        slot = svs.lobby.slots[2], slot.type = LOBBY_SLOT_CLOSED, slot.name[0] = '\0';
        SV_LobbySetSlot(2, &slot);
        T_EQ(dave->state, cs_zombie);
        T_ASSERT(slp_got_disconnect(&d));
        T_STREQ(Cvar_String("sv_lobby_waiting", "0"), "0");
    }

    if (c.sock > 0) close(c.sock);
    if (d.sock > 0) close(d.sock);
    slp_teardown(&a, &b);
}

/* Overwriting a guest seated in an observer row to Open or Closed kicks them and keeps the observer team intact. */
TEST(server_lobby_kick, overwriting_guest_observer_slot_kicks_them) {
    slpGuest_t a, b;
    client_t *alice, *bob;
    lobbySlot_t row, seen = { 0 };
    uint32_t teams = 0;

    T_ASSERT(slp_lobby());
    row = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = 5, .type = LOBBY_SLOT_OPEN,
                         .team = LOBBY_TEAM_OBSERVER, .color = 5, .difficulty = 1, .handicap = 100 };
    SV_LobbySetSlot(2, &row);
    T_NOT_NULL(alice = slp_join(&a, "Alice")); /* takes slot 1 */
    T_NOT_NULL(bob = slp_join(&b, "Bob"));     /* takes observer slot 2 */
    T_EQ(bob->lobby_slot, 2);
    T_EQ(svs.lobby.slots[2].team, LOBBY_TEAM_OBSERVER);
    T_ASSERT(slp_read_slot(&a, 2, &seen, &teams));
    T_ASSERT(slp_read_slot(&b, 2, &seen, &teams));

    row = svs.lobby.slots[2], row.type = LOBBY_SLOT_CLOSED, row.name[0] = '\0';
    SV_LobbySetSlot(2, &row);
    SV_LobbyBroadcastSetup();
    T_EQ(bob->state, cs_zombie);
    T_EQ(bob->lobby_slot, MAX_PLAYERS);
    T_ASSERT(slp_got_disconnect(&b));
    T_EQ(svs.lobby.slots[2].type, LOBBY_SLOT_CLOSED);
    T_EQ(svs.lobby.slots[2].team, LOBBY_TEAM_OBSERVER);
    T_ASSERT(!svs.lobby.slots[2].occupied);
    T_EQ(alice->state, cs_connected);
    T_ASSERT(slp_read_slot(&a, 2, &seen, &teams));
    T_EQ(seen.type, LOBBY_SLOT_CLOSED); T_EQ(seen.team, LOBBY_TEAM_OBSERVER);
    slp_teardown(&a, &b);
}

/* Host's loopback client cannot be overwritten/kicked (even after moving seats), and valid guest updates, moves,
 * unoccupied slot edits and countdown-refused edits never falsely kick anyone. */
TEST(server_lobby_kick, host_slot_cannot_be_overwritten_and_valid_updates_do_not_kick) {
    uint32_t const seat_picks[] = { SLP_ALL | LOBBY_PICK_SEAT, SLP_ALL | LOBBY_PICK_SEAT,
                                    SLP_ALL | LOBBY_PICK_SEAT, SLP_ALL | LOBBY_PICK_SEAT };
    slpGuest_t a;
    client_t *alice;
    lobbySlot_t slot;

    T_ASSERT(slp_lobby());
    T_NOT_NULL(alice = slp_join(&a, "Alice"));
    SV_LobbySetPicks(4, seat_picks, 4);
    uint32_t const rev_before = svs.lobby.revision;

    /* Refusing Computer, Open, Closed and hidden on host slot 0. */
    lobbySlotType_t const bad_types[] = { LOBBY_SLOT_COMPUTER, LOBBY_SLOT_OPEN, LOBBY_SLOT_CLOSED };
    FOR_LOOP(i, 3) {
        slot = svs.lobby.slots[0], slot.type = bad_types[i];
        SV_LobbySetSlot(0, &slot);
        T_EQ(svs.clients[0].state, cs_connected);
        T_EQ(svs.clients[0].lobby_slot, 0);
        T_EQ(svs.lobby.slots[0].type, LOBBY_SLOT_HUMAN);
        T_ASSERT(svs.lobby.slots[0].occupied && svs.lobby.slots[0].client == 0);
        T_EQ(svs.lobby.revision, rev_before);
    }
    slot = svs.lobby.slots[0], slot.visible = false;
    SV_LobbySetSlot(0, &slot);
    T_ASSERT(svs.lobby.slots[0].visible && svs.lobby.slots[0].occupied && svs.clients[0].state == cs_connected);

    /* Host updating its own race still works; moving host to slot 2 still protects slot 2. */
    slot = svs.lobby.slots[0], slot.race = kPlayerRaceOrc;
    SV_LobbySetSlot(0, &slot);
    T_EQ(svs.lobby.slots[0].race, kPlayerRaceOrc);
    T_ASSERT(SV_LobbySeat(0, 2));
    T_EQ(svs.clients[0].lobby_slot, 2);
    slot = svs.lobby.slots[2], slot.type = LOBBY_SLOT_CLOSED;
    SV_LobbySetSlot(2, &slot);
    T_EQ(svs.clients[0].state, cs_connected); T_EQ(svs.clients[0].lobby_slot, 2);
    T_EQ(svs.lobby.slots[2].type, LOBBY_SLOT_HUMAN);

    /* Valid guest operations never kick: human republish, seat move, unoccupied edit, countdown lock. */
    slot = svs.lobby.slots[1], slot.race = kPlayerRaceUndead;
    SV_LobbySetSlot(1, &slot);
    T_EQ(alice->state, cs_connected); T_EQ(svs.lobby.slots[1].race, kPlayerRaceUndead);
    T_ASSERT(SV_LobbySeat(1, 3));
    T_EQ(alice->state, cs_connected); T_EQ(alice->lobby_slot, 3);
    slot = svs.lobby.slots[0], slot.type = LOBBY_SLOT_COMPUTER; /* slot 0 is now open (host moved to 2) */
    SV_LobbySetSlot(0, &slot);
    T_EQ(svs.lobby.slots[0].type, LOBBY_SLOT_COMPUTER);
    T_EQ(alice->state, cs_connected); T_EQ(svs.clients[0].state, cs_connected);
    T_ASSERT(SV_LobbyStartCountdown());
    slot = svs.lobby.slots[3], slot.type = LOBBY_SLOT_CLOSED;
    SV_LobbySetSlot(3, &slot);
    T_EQ(alice->state, cs_connected); T_EQ(alice->lobby_slot, 3);
    slp_teardown(&a, NULL);
}
