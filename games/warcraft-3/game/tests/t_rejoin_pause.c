#ifdef BZ_TESTS
/* A host may wait for LAN guests without spending a player's Pause Game timeout (#1093). */
#include "test.h"
#include "../g_local.h"

static bool rejoin_paused;
static __typeof__(gi.CvarString) rejoin_old_cvar;
static __typeof__(gi.SetPaused) rejoin_old_pause;
static mapInfo_t rejoin_map;

static void rejoin_pause(bool paused) { rejoin_paused = paused; }

static cstring_t rejoin_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "sv_rejoin_pause") ? "1" : rejoin_old_cvar(name, fallback);
}

/* Three human seats keep the menu's multiplayer rules even when two connections go away. */
static void rejoin_start(void) {
    memset(&rejoin_map, 0, sizeof(rejoin_map));
    level.mapinfo = &rejoin_map;
    FOR_LOOP(i, 3) {
        rejoin_map.players[i].used = true;
        rejoin_map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].connected = true;
    }
    rejoin_old_cvar = gi.CvarString;
    rejoin_old_pause = gi.SetPaused;
    gi.SetPaused = rejoin_pause;
    rejoin_paused = false;
}

static void rejoin_end(void) {
    gi.CvarString = rejoin_old_cvar;
    gi.SetPaused = rejoin_old_pause;
}

static void rejoin_lost(uint32_t player) {
    globals.ClientDisconnect(G_GetPlayerEntityByNumber(player));
    globals.PlayerConnection(player, PLAYER_CONNECTION_LOST, 10);
}

static void rejoin_return(uint32_t player) {
    G_SetClientConnected(G_GetPlayerEntityByNumber(player), true);
    globals.PlayerConnection(player, PLAYER_CONNECTION_RETURNED, 0);
}

TEST(wc3_rejoin_pause, waits_for_the_last_guest_to_return_or_expire) {
    rejoin_start();
    rejoin_lost(1);
    T_ASSERT(!rejoin_paused);
    rejoin_return(1);
    gi.CvarString = rejoin_cvar;
    rejoin_lost(1);
    T_ASSERT(rejoin_paused);
    T_ASSERT(strstr(game.clients[0].message.lines[0].text, "Resume Game"));
    T_ASSERT(G_PauseRefuses(G_GetPlayerEntityByNumber(0), 1, (cstring_t[]){ "select" }));
    T_EQ(level.pause.used[1], 0);
    rejoin_lost(2);
    rejoin_return(1);
    T_ASSERT(rejoin_paused);
    globals.PlayerConnection(2, PLAYER_CONNECTION_GONE, 0);
    T_ASSERT(!rejoin_paused);
    T_ASSERT(game.clients[2].jass.left);
    rejoin_lost(1);
    T_ASSERT(rejoin_paused);
    rejoin_return(1);
    T_ASSERT(!rejoin_paused);
    T_ASSERT(!game.clients[1].jass.left);
    rejoin_end();
}

TEST(wc3_rejoin_pause, early_resume_keeps_the_slot_and_protects_a_later_manual_pause) {
    rejoin_start();
    gi.CvarString = rejoin_cvar;
    edict_t *host = G_GetPlayerEntityByNumber(0);
    rejoin_lost(1);
    T_ASSERT(rejoin_paused);
    G_ClientCommand(host, 1, (cstring_t[]){ "menu_resume_game" });
    T_ASSERT(!rejoin_paused);
    T_ASSERT(!game.clients[1].jass.left);
    G_ClientCommand(host, 1, (cstring_t[]){ "menu_pause_game" });
    rejoin_lost(2);
    rejoin_return(1);
    rejoin_return(2);
    T_ASSERT(rejoin_paused);
    T_EQ(level.pause.used[0], 1);
    G_ClientCommand(host, 1, (cstring_t[]){ "menu_resume_game" });
    T_ASSERT(!rejoin_paused);
    rejoin_end();
}

TEST(wc3_rejoin_pause, spectators_and_finished_players_do_not_stop_play) {
    rejoin_start();
    gi.CvarString = rejoin_cvar;
    game.clients[1].ps.stats[PLAYERSTATE_OBSERVER] = 1;
    rejoin_lost(1);
    T_ASSERT(!rejoin_paused);
    game.clients[2].jass.removed = true;
    rejoin_lost(2);
    T_ASSERT(!rejoin_paused);
    rejoin_end();
}
#endif
