/* test_server_lobby_join.c — the colour a guest gets when it joins a LAN lobby (issue #635). Retail 1.29.2 (Adrenaline,
 * measured for #572) gives a joining guest the first colour no playing slot holds, and the open slot's own team: the
 * guest got blue and Team 2 after the host's red; a computer added after the guest left blue got blue and Team 4. An
 * open slot shows a colour that another player may have taken meanwhile, so the server picks again at the join. The
 * host's screen does the same for a computer (test_menu_lobby_join.c). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SLJ_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP) // a melee map's slot

/* A four-slot lobby: the host (client 0) in slot 0 on colour `host`, three open slots on their own colours and teams,
 * and Alice (client 1) connected but not yet seated. */
static void slj_lobby(uint32_t host, uint32_t picks) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 4, svs.lobby.teams = 4, svs.num_clients = 2;
    FOR_LOOP(i, 4)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = LOBBY_SLOT_OPEN, .team = i, .color = i, .difficulty = 1, .handicap = 100, .picks = picks };
    svs.lobby.slots[0] = (lobbySlot_t){ .visible = true, .occupied = true, .client = 0, .map_player = 0,
        .type = LOBBY_SLOT_HUMAN, .color = host, .difficulty = 1, .handicap = 100, .picks = picks, .name = "Host" };
    FOR_LOOP(i, 2) {
        svs.clients[i].state = cs_connected, svs.clients[i].lobby_slot = MAX_PLAYERS;
        svs.clients[i].playernum = MAX_PLAYERS;
        snprintf(svs.clients[i].name, sizeof(svs.clients[i].name), "%s", i ? "Alice" : "Host");
    }
    svs.clients[0].lobby_slot = 0, svs.clients[0].playernum = 0;
}

TEST(server_lobby_join, a_guest_gets_the_first_colour_nobody_plays) {
    slj_lobby(0, SLJ_PICKS); /* the host on red: Alice gets blue and slot 1's Team 2 */
    T_ASSERT(SV_LobbyAssignClient(1, false));
    T_EQ(svs.clients[1].lobby_slot, 1);
    T_EQ(svs.lobby.slots[1].color, 1);
    T_EQ(svs.lobby.slots[1].team, 1);
    slj_lobby(1, SLJ_PICKS); /* the host took the open slot's blue: Alice gets red, the first free */
    T_ASSERT(SV_LobbyAssignClient(1, false));
    T_EQ(svs.clients[1].lobby_slot, 1);
    T_EQ(svs.lobby.slots[1].color, 0);
    T_EQ(svs.lobby.slots[1].team, 1);
}

TEST(server_lobby_join, a_map_that_fixes_the_colour_keeps_the_slots) {
    slj_lobby(1, LOBBY_PICK_HANDICAP); /* Fixed Player Settings: the slot's colour is the map player's */
    T_ASSERT(SV_LobbyAssignClient(1, false));
    T_EQ(svs.lobby.slots[1].color, 1);
}
