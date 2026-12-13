/* test_server_lobby_seats.c — a map's custom forces in the LAN lobby (issue #634). Retail 1.29.2 (WarChasers, two
 * forces) lists the forces in a player's team popup; picking one moves the player to an open slot of that force and
 * leaves its own open, and a force with no open slot is refused. The host's game marks such slots LOBBY_PICK_SEAT; the
 * server moves the player that asks (SV_LobbyPick), the host's own client 0 as a guest. The screen's side is
 * test_menu_lobby_seats.c. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SLS_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_HANDICAP | LOBBY_PICK_SEAT) // a WarChasers slot

/* Two forces of two slots: the host (client 0) and Alice (client 1) in force 0, then an open slot and a computer in
 * force 1. Each slot has its own race and colour, as Fixed Player Settings gives them. */
static void sls_lobby(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 4, svs.lobby.teams = 2, svs.num_clients = 2;
    FOR_LOOP(i, 4)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = i == 3 ? LOBBY_SLOT_COMPUTER : LOBBY_SLOT_OPEN, .race = (playerRace_t)(kPlayerRaceHuman + i),
            .team = i / 2, .color = i, .difficulty = 1, .handicap = 100, .picks = SLS_PICKS };
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_connected, cl->lobby_slot = i, cl->playernum = i;
        snprintf(cl->name, sizeof(cl->name), "%s", i ? "Alice" : "Host");
        svs.lobby.slots[i].type = LOBBY_SLOT_HUMAN, svs.lobby.slots[i].occupied = true, svs.lobby.slots[i].client = i;
        snprintf(svs.lobby.slots[i].name, sizeof(svs.lobby.slots[i].name), "%s", cl->name);
    }
}

/* The client's pick of `team`, its slot's other choices as they are, as its screen sends lobby_pick. */
static bool sls_pick(uint32_t clientnum, uint32_t team) {
    lobbySlot_t pick = svs.lobby.slots[svs.clients[clientnum].lobby_slot];
    pick.team = team;
    return SV_LobbyPick(clientnum, &pick);
}

TEST(server_lobby_seats, a_player_moves_to_an_open_slot_of_the_force_it_picks) {
    lobbySlot_t const *open = &svs.lobby.slots[1], *seat = &svs.lobby.slots[2];
    uint32_t revision;

    sls_lobby();
    revision = svs.lobby.revision;
    T_ASSERT(sls_pick(1, 1));
    T_EQ(svs.clients[1].lobby_slot, 2);
    T_EQ(svs.clients[1].playernum, 2); /* the new slot's map player */
    T_ASSERT(seat->occupied && seat->type == LOBBY_SLOT_HUMAN && seat->client == 1);
    T_STREQ(seat->name, "Alice");
    T_EQ(seat->team, 1); /* the slot keeps what the host set for it */
    T_EQ(seat->race, kPlayerRaceUndead);
    T_EQ(seat->color, 2);
    T_ASSERT(!open->occupied && open->type == LOBBY_SLOT_OPEN && open->client == MAX_CLIENTS);
    T_ASSERT(svs.lobby.revision != revision);
    /* Back to force 0, whose slot 1 is open again. */
    T_ASSERT(sls_pick(1, 0));
    T_EQ(svs.clients[1].lobby_slot, 1);
    T_ASSERT(open->occupied && open->client == 1 && !seat->occupied && seat->type == LOBBY_SLOT_OPEN);
}

TEST(server_lobby_seats, a_force_without_an_open_slot_is_refused) {
    sls_lobby();
    T_ASSERT(sls_pick(1, 1)); /* Alice takes force 1's open slot; the computer holds the other */
    T_ASSERT(!sls_pick(0, 1));
    T_EQ(svs.clients[0].lobby_slot, 0);
    T_ASSERT(svs.lobby.slots[0].occupied && svs.lobby.slots[0].team == 0);
    T_ASSERT(!sls_pick(1, 2)); /* two forces: 0 and 1 */
    T_EQ(svs.clients[1].lobby_slot, 2);
    svs.lobby.starting = true; /* Start locks the team */
    T_ASSERT(!sls_pick(1, 0));
    T_EQ(svs.clients[1].lobby_slot, 2);
}
