/* test_server_lobby_load.c — a LAN lobby made from a multiplayer save (issue #554 part 3,
 * docs/games/warcraft-3/multiplayer-save-load.md). The host names the save (lobby_load), which must be a game on the
 * lobby's map; the countdown's last step then loads the save in place of the map, and each saved player whose row
 * nobody took leaves at the game's first frame, as 1.29.2's "has left the game.". */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

extern char test_cbuf_last[256];
void SV_RunGameFrame(void); /* server/sv_main.c: one game frame */
void test_client_stubs_set_fs_root(cstring_t root);

#define SLL_MAP "Maps\\Download\\Two Rivers.w3x"
#define SLL_SAVE "sll-save"

static struct game_export sll_ge;
static uint32_t sll_gone, sll_frames;

/* The save's header as the game reads it: a game on SLL_MAP, whatever the name. */
static bool sll_save_lobby(cstring_t path, saveLobby_t *out) {
    (void)path;
    memset(out, 0, sizeof(*out));
    strlcpy(out->map, SLL_MAP, sizeof(out->map));
    return true;
}
static void sll_connection(uint32_t player, playerConnection_t state, uint32_t hold) {
    (void)hold;
    if (state == PLAYER_CONNECTION_GONE) sll_gone |= 1u << player;
}
static void sll_run_frame(void) { T_EQ(sll_gone, 0x5u); sll_frames++; } /* the leaves come before the frame */

/* A lobby on SLL_MAP: the host's own row, a saved player's row taken, two saved players' rows still Open and an
 * observer's open row. */
static void sll_lobby(void) {
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    sll_ge = (struct game_export){ .GetSaveLobby = sll_save_lobby, .PlayerConnection = sll_connection,
                                   .RunFrame = sll_run_frame };
    ge = &sll_ge;
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 5;
    strlcpy(svs.lobby.map_path, SLL_MAP, sizeof(svs.lobby.map_path));
    FOR_LOOP(i, 5)
        svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i,
            .type = i == 1 ? LOBBY_SLOT_HUMAN : i == 3 ? LOBBY_SLOT_COMPUTER : LOBBY_SLOT_OPEN, .team = i };
    svs.lobby.slots[1].occupied = true; /* the host took player 1's row */
    svs.lobby.slots[4].team = LOBBY_TEAM_OBSERVER, svs.lobby.slots[4].map_player = 12;
    sll_gone = sll_frames = 0, test_cbuf_last[0] = '\0';
    test_client_stubs_set_fs_root(Test_TempPath("lobby-load")); /* a folder the save's path names; never opened */
}

TEST(server_lobby_load, a_lobby_loads_a_save_of_its_own_map) {
    sll_lobby();
    T_ASSERT(SV_LobbyLoad(SLL_SAVE));
    T_STREQ(svs.lobby.load, SLL_SAVE);
    T_ASSERT(SV_LobbyLoad(""));
    T_STREQ(svs.lobby.load, "");
    strlcpy(svs.lobby.map_path, "Maps\\Download\\Other.w3x", sizeof(svs.lobby.map_path));
    T_ASSERT(!SV_LobbyLoad(SLL_SAVE)); /* a game on another map */
    T_STREQ(svs.lobby.load, "");
    sll_lobby();
    svs.lobby.starting = true;
    T_ASSERT(!SV_LobbyLoad(SLL_SAVE)); /* the count has begun: the lobby stays as it was at Start */
    ge = NULL;
    test_client_stubs_set_fs_root(NULL);
}

TEST(server_lobby_load, the_countdown_loads_the_save_in_place_of_the_map) {
    sll_lobby();
    T_ASSERT(SV_LobbyLoad(SLL_SAVE));
    svs.lobby.starting = true, svs.lobby.countdown = 1, svs.lobby.countdown_next = svs.realtime = 1;
    SV_LobbyCountdownFrame();
    T_STREQ(test_cbuf_last, "mpload \"" SLL_SAVE "\"\n");
    sll_lobby(); /* a lobby with no save loads its map */
    svs.lobby.starting = true, svs.lobby.countdown = 1, svs.lobby.countdown_next = svs.realtime = 1;
    SV_LobbyCountdownFrame();
    T_STREQ(test_cbuf_last, "map \"" SLL_MAP "\"\n");
    ge = NULL;
    test_client_stubs_set_fs_root(NULL);
}

TEST(server_lobby_load, the_saved_players_nobody_took_leave_at_the_first_frame) {
    sll_lobby();
    T_EQ(SV_LobbyLoadGone(), 0u); /* no save: an open row is only open */
    T_ASSERT(SV_LobbyLoad(SLL_SAVE));
    T_EQ(SV_LobbyLoadGone(), 0x5u); /* players 0 and 2; the host's, the computer's and the observer's rows stay */
    sv.load_gone = SV_LobbyLoadGone();
    SV_RunGameFrame();
    T_EQ(sll_frames, 1u);
    T_EQ(sv.load_gone, 0u);
    SV_RunGameFrame(); /* told once: the next frame tells nobody again */
    T_EQ(sll_gone, 0x5u);
    T_EQ(sll_frames, 2u);
    ge = NULL;
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
    test_client_stubs_set_fs_root(NULL);
}
