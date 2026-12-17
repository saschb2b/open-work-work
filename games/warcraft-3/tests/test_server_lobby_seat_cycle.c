/* test_server_lobby_seat_cycle.c — a player's own pick in its team popup under a map's custom forces (issue #1204).
 * Retail 1.29.2 (host's Team popup, 2026-12-13): picking the own force moves the player to the next open slot of that
 * force after its own, wrapping, past Closed, computer and taken slots (WarChasers 1->2->3->4->1); picking another
 * force gives its first open slot (Extreme Candy War 2004 1->7, and 2 with 1 Closed); a force with no open slot is
 * refused. The screen asks with lobby_seat <team>, a move only; a lobby_pick of the slot's own team never moves. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SLC_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_HANDICAP | LOBBY_PICK_SEAT) // a WarChasers slot

/* Two forces of four slots: the host (client 0) in slot 0 and Alice (client 1) in slot 5; every other slot open. */
static void slc_lobby(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 8, svs.lobby.teams = 2, svs.num_clients = 2;
    FOR_LOOP(i, 8)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = LOBBY_SLOT_OPEN, .race = (playerRace_t)(kPlayerRaceHuman + i % 4), .team = i / 4, .color = i,
            .difficulty = 1, .handicap = 100, .picks = SLC_PICKS };
    FOR_LOOP(i, 2) {
        uint32_t const slot = i ? 5 : 0;
        client_t *cl = &svs.clients[i];
        cl->state = cs_connected, cl->lobby_slot = slot, cl->playernum = slot;
        snprintf(cl->name, sizeof(cl->name), "%s", i ? "Alice" : "Host");
        svs.lobby.slots[slot].type = LOBBY_SLOT_HUMAN, svs.lobby.slots[slot].occupied = true;
        svs.lobby.slots[slot].client = i;
        snprintf(svs.lobby.slots[slot].name, sizeof(svs.lobby.slots[slot].name), "%s", cl->name);
    }
}

static uint32_t slc_seat(uint32_t clientnum) { return svs.clients[clientnum].lobby_slot; }

TEST(server_lobby_seat_cycle, the_own_force_gives_the_next_open_slot_and_wraps) {
    slc_lobby();
    T_ASSERT(SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 1);
    T_ASSERT(svs.lobby.slots[0].type == LOBBY_SLOT_OPEN && !svs.lobby.slots[0].occupied);
    T_EQ(svs.lobby.slots[1].race, kPlayerRaceOrc); /* the slot keeps what the host set for it */
    T_EQ(svs.lobby.slots[1].color, 1);
    T_ASSERT(SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 2);
    T_ASSERT(SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 3);
    T_ASSERT(SV_LobbySeat(0, 0)); /* the force's last slot wraps to its first */
    T_EQ(slc_seat(0), 0);
    T_EQ(slc_seat(1), 5); /* Alice stays where she is */
}

TEST(server_lobby_seat_cycle, closed_computer_and_taken_slots_are_skipped) {
    slc_lobby();
    svs.lobby.slots[1].type = LOBBY_SLOT_CLOSED;
    T_ASSERT(SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 2);
    svs.lobby.slots[3].type = LOBBY_SLOT_COMPUTER;
    T_ASSERT(SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 0);
    /* Force 1: Alice in 5; the host's move gives 4, then past Alice to 6. */
    T_ASSERT(SV_LobbySeat(0, 1));
    T_EQ(slc_seat(0), 4);
    T_ASSERT(SV_LobbySeat(0, 1));
    T_EQ(slc_seat(0), 6);
    T_EQ(slc_seat(1), 5);
    T_ASSERT(svs.lobby.slots[5].client == 1 && svs.lobby.slots[5].occupied);
}

TEST(server_lobby_seat_cycle, another_force_gives_its_first_open_slot) {
    slc_lobby();
    T_ASSERT(SV_LobbySeat(1, 0)); /* Alice from 5: force 0's first open slot, 1 (the host holds 0) */
    T_EQ(slc_seat(1), 1);
    T_ASSERT(svs.lobby.slots[5].type == LOBBY_SLOT_OPEN);
    svs.lobby.slots[4].type = LOBBY_SLOT_CLOSED;
    T_ASSERT(SV_LobbySeat(0, 1)); /* the host: 4 is Closed, so 5 */
    T_EQ(slc_seat(0), 5);
}

TEST(server_lobby_seat_cycle, a_move_without_an_open_slot_is_refused) {
    slc_lobby();
    FOR_LOOP(i, 3) svs.lobby.slots[1 + i].type = LOBBY_SLOT_CLOSED;
    T_ASSERT(!SV_LobbySeat(0, 0)); /* the host's own force has no other open slot */
    T_EQ(slc_seat(0), 0);
    T_ASSERT(svs.lobby.slots[0].occupied && svs.lobby.slots[0].client == 0);
    T_ASSERT(!SV_LobbySeat(0, 2)); /* two forces: 0 and 1 */
    svs.lobby.starting = true; /* Start locks the seats */
    T_ASSERT(!SV_LobbySeat(1, 1));
    T_EQ(slc_seat(1), 5);
}

TEST(server_lobby_seat_cycle, only_a_seated_player_with_a_seat_pick_moves) {
    slc_lobby();
    FOR_LOOP(i, 8) svs.lobby.slots[i].picks = LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_HANDICAP;
    T_ASSERT(!SV_LobbySeat(0, 0)); /* a free map's team is the slot's: nothing to move to */
    T_EQ(slc_seat(0), 0);
    FOR_LOOP(i, 8) svs.lobby.slots[i].picks = 0; /* a saved game's lobby locks every row */
    T_ASSERT(!SV_LobbySeat(0, 1));
    T_EQ(slc_seat(0), 0);
    slc_lobby();
    T_ASSERT(!SV_LobbySeat(2, 0)); /* no such client */
    sv.state = ss_game;
    T_ASSERT(!SV_LobbySeat(0, 0));
    T_EQ(slc_seat(0), 0);
}

/* A lobby_pick of the slot's own team (its race, handicap, or the same settings again) never moves the player. */
TEST(server_lobby_seat_cycle, a_pick_of_the_own_team_never_moves) {
    lobbySlot_t pick;

    slc_lobby();
    pick = svs.lobby.slots[0];
    T_ASSERT(SV_LobbyPick(0, &pick)); /* the same settings again */
    T_EQ(slc_seat(0), 0);
    pick.handicap = 90;
    T_ASSERT(SV_LobbyPick(0, &pick));
    T_EQ(slc_seat(0), 0);
    T_EQ(svs.lobby.slots[0].handicap, 90);
    pick.race = kPlayerRaceOrc;
    T_ASSERT(SV_LobbyPick(0, &pick));
    T_EQ(slc_seat(0), 0);
    T_ASSERT(svs.lobby.slots[1].type == LOBBY_SLOT_OPEN && !svs.lobby.slots[1].occupied);
}

/* The command a player's screen sends, through the server's own client-command table. */
TEST(server_lobby_seat_cycle, lobby_seat_is_a_client_command) {
    cstring_t argv[] = { "lobby_seat", "0" };

    slc_lobby();
    FOR_LOOP(i, 2) svs.clients[i].state = cs_zombie; /* no channel to send the new setup on */
    SV_LobbySeatClient_f(&svs.clients[0], 2, argv);
    T_EQ(slc_seat(0), 1);
    SV_LobbySeatClient_f(&svs.clients[0], 1, argv); /* no team: refused */
    T_EQ(slc_seat(0), 1);
}

/* Three forces (e.g. 3-team custom map): host and guest switch across all three forces and cycle open slots. */
TEST(server_lobby_seat_cycle, three_forces_host_and_guest_switch_and_cycle) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 9, svs.lobby.teams = 3, svs.num_clients = 2;
    FOR_LOOP(i, 9)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = LOBBY_SLOT_OPEN, .race = kPlayerRaceHuman, .team = i / 3, .color = i,
            .difficulty = 1, .handicap = 100, .picks = SLC_PICKS };
    FOR_LOOP(i, 2) {
        uint32_t const slot = i ? 3 : 0;
        client_t *cl = &svs.clients[i];
        cl->state = cs_connected, cl->lobby_slot = slot, cl->playernum = slot;
        snprintf(cl->name, sizeof(cl->name), "%s", i ? "Alice" : "Host");
        svs.lobby.slots[slot].type = LOBBY_SLOT_HUMAN, svs.lobby.slots[slot].occupied = true;
        svs.lobby.slots[slot].client = i;
        snprintf(svs.lobby.slots[slot].name, sizeof(svs.lobby.slots[slot].name), "%s", cl->name);
    }
    T_ASSERT(SV_LobbySeat(1, 2)); /* guest switches from team 1 to team 2's first open slot */
    T_EQ(slc_seat(1), 6);
    T_ASSERT(SV_LobbySeat(1, 2)); /* guest cycles within team 2 */
    T_EQ(slc_seat(1), 7);
    T_ASSERT(SV_LobbySeat(1, 2));
    T_EQ(slc_seat(1), 8);
    T_ASSERT(SV_LobbySeat(1, 2)); /* wraps to team 2's first open slot */
    T_EQ(slc_seat(1), 6);
    T_ASSERT(SV_LobbySeat(1, 0)); /* guest switches to team 0, skipping host in slot 0 */
    T_EQ(slc_seat(1), 1);
    T_ASSERT(SV_LobbySeat(0, 0)); /* host cycles within team 0, skipping guest in slot 1 */
    T_EQ(slc_seat(0), 2);
}
