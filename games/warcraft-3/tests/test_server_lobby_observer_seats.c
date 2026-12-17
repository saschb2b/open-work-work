/* test_server_lobby_observer_seats.c — the observers on a map's forces (issue #556). In 1.29.2's LAN lobby on
 * WarChasers under Full Observers (2026-12-13) a player's team popup ends with Observer, which moves it to the first
 * open observer row, and that row's popup lists the forces again. The host publishes such player slots with
 * LOBBY_PICK_SEAT | LOBBY_PICK_OBSERVE and the observer rows with LOBBY_PICK_TEAM | LOBBY_PICK_SEAT |
 * LOBBY_PICK_OBSERVE; the server moves the player as for a force (SV_LobbyMoveSeat). test_menu_lobby_start.c is the
 * screen's side. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SLO_PLAYER (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_HANDICAP | LOBBY_PICK_SEAT | \
                    LOBBY_PICK_OBSERVE) // a force's slot under Full Observers
#define SLO_WATCH (LOBBY_PICK_TEAM | LOBBY_PICK_SEAT | LOBBY_PICK_OBSERVE) // an observer row on a forces map

/* Force 0: the host (client 0) and Alice (client 1); force 1: a computer; then two open observer rows. */
static void slo_lobby(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 5, svs.lobby.teams = 2, svs.num_clients = 2;
    FOR_LOOP(i, 5)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = i == 2 ? LOBBY_SLOT_COMPUTER : LOBBY_SLOT_OPEN, .team = i < 2 ? 0 : i == 2 ? 1 : LOBBY_TEAM_OBSERVER,
            .color = i, .difficulty = 1, .handicap = 100, .picks = i < 3 ? SLO_PLAYER : SLO_WATCH };
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_connected, cl->lobby_slot = i, cl->playernum = i;
        snprintf(cl->name, sizeof(cl->name), "%s", i ? "Alice" : "Host");
        svs.lobby.slots[i].type = LOBBY_SLOT_HUMAN, svs.lobby.slots[i].occupied = true, svs.lobby.slots[i].client = i;
        snprintf(svs.lobby.slots[i].name, sizeof(svs.lobby.slots[i].name), "%s", cl->name);
    }
}

static bool slo_pick(uint32_t clientnum, uint32_t team) {
    lobbySlot_t pick = svs.lobby.slots[svs.clients[clientnum].lobby_slot];
    pick.team = team;
    return SV_LobbyPick(clientnum, &pick);
}

TEST(server_lobby_observer_seats, a_player_watches_from_the_first_open_observer_row_and_comes_back) {
    lobbySlot_t const *row = &svs.lobby.slots[3];

    slo_lobby();
    T_ASSERT(slo_pick(1, LOBBY_TEAM_OBSERVER));
    T_EQ(svs.clients[1].lobby_slot, 3);
    T_ASSERT(row->occupied && row->type == LOBBY_SLOT_HUMAN && row->client == 1 && row->team == LOBBY_TEAM_OBSERVER);
    T_ASSERT(!svs.lobby.slots[1].occupied && svs.lobby.slots[1].type == LOBBY_SLOT_OPEN);
    T_ASSERT(slo_pick(0, LOBBY_TEAM_OBSERVER)); /* the next open observer row */
    T_EQ(svs.clients[0].lobby_slot, 4);
    T_ASSERT(!slo_pick(1, 1)); /* force 1 is the computer's */
    T_ASSERT(slo_pick(1, 0));
    T_EQ(svs.clients[1].lobby_slot, 0);
    T_ASSERT(!row->occupied && row->type == LOBBY_SLOT_OPEN && row->team == LOBBY_TEAM_OBSERVER);
}

/* Clicking Observers: again cycles open observer rows (measured 1.29.2, #2766), and returning to a force succeeds
 * even if another playing slot happens to hold the observer row's colour (moving takes the force slot's colour). */
TEST(server_lobby_observer_seats, an_observer_cycles_rows_and_returns_when_row_colour_is_held) {
    slo_lobby();
    T_ASSERT(SV_LobbySeat(1, LOBBY_TEAM_OBSERVER));
    T_EQ(svs.clients[1].lobby_slot, 3);
    T_ASSERT(SV_LobbySeat(1, LOBBY_TEAM_OBSERVER)); /* next open observer row */
    T_EQ(svs.clients[1].lobby_slot, 4);
    T_ASSERT(SV_LobbySeat(1, LOBBY_TEAM_OBSERVER)); /* wraps back to first open observer row */
    T_EQ(svs.clients[1].lobby_slot, 3);
    svs.lobby.slots[0].color = svs.lobby.slots[3].color; /* host holds the observer row's colour */
    T_ASSERT(SV_LobbySeat(1, 0));
    T_EQ(svs.clients[1].lobby_slot, 1);
    T_ASSERT(!svs.lobby.slots[3].occupied && svs.lobby.slots[3].type == LOBBY_SLOT_OPEN);
}
