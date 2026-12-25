#ifdef BZ_TESTS
/*
 * t_host_transfer.c — the game's part of a LAN game that goes on at another machine (session/g_host_transfer.c, #2936,
 * docs/architecture/host-migration.md): who may hold a copy of it, what a copy is worth, how the host's own player leaves
 * and what everybody reads. The server's part is in games/warcraft-3/tests/test_server_handover.c, the guest's in
 * test_client_handover.c.
 */
#include "t_utils.h"
#include "common/game_options.h"
#include "../session/g_host_transfer.h"

extern player_t *currentplayer;

#define HTF_PLAYERS 3 // humans; player 0 is on the host's machine

static mapInfo_t htf_info;
static mapInfo_t const *htf_old_info;
static __typeof__(gi.RequestSession) htf_old_request;
static __typeof__(gi.ClientIsLocal) htf_old_local;
static sessionAction_t htf_action;
static char htf_arg[64];
static char htf_names[HTF_PLAYERS][8] = { "Anna", "Ben", "Cleo" };

static void htf_request(sessionAction_t action, cstring_t arg) {
    htf_action = action;
    snprintf(htf_arg, sizeof(htf_arg), "%s", arg ? arg : "");
}
static bool htf_local(edict_t *ent) { return ent == g_edicts; }

/* A running network game of three humans. */
static void htf_begin(void) {
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    htf_old_info = level.mapinfo, htf_old_request = gi.RequestSession, htf_old_local = gi.ClientIsLocal;
    memset(&htf_info, 0, sizeof(htf_info));
    FOR_LOOP(i, HTF_PLAYERS) {
        gameClient_t *client = game.clients + i;
        htf_info.players[i].used = true, htf_info.players[i].playerType = kPlayerTypeHuman;
        client->mapplayer = htf_info.players + i;
        client->ps.number = i, client->ps.name = htf_names[i], client->connected = true;
        g_edicts[i].client = client;
    }
    level.mapinfo = &htf_info;
    gi.RequestSession = htf_request, gi.ClientIsLocal = htf_local;
    htf_action = SESSION_NONE, htf_arg[0] = '\0';
}

static void htf_end(void) {
    level.mapinfo = htf_old_info;
    level.setup.map_flags = 0;
    gi.RequestSession = htf_old_request, gi.ClientIsLocal = htf_old_local;
    reset_entities();
}

/* A Footman that the map's script made. */
static edict_t *htf_footman(void) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           " call CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
                           "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].class_id == BZ_WC3_UNIT_FOOTMAN) return &g_edicts[i];
    return NULL;
}

/* The newest line a player reads. */
static cstring_t htf_line(uint32_t player) { return game.clients[player].message.lines[0].text; }

/* A copy shows the whole map: Host Keeps Saves forbids it as it forbids a guest's save, and so does whoever only watches
 * or is out of the game. */
TEST(wc3_host_transfer, a_playing_guest_may_hold_a_copy) {
    htf_begin();
    T_ASSERT(globals.CanHost(&g_edicts[1]));
    T_ASSERT(globals.CanHost(&g_edicts[2]));
    game.clients[1].ps.stats[PLAYERSTATE_OBSERVER] = 1;
    T_ASSERT(!globals.CanHost(&g_edicts[1]));
    game.clients[1].ps.stats[PLAYERSTATE_OBSERVER] = 0;
    game.clients[2].jass.removed = true;
    T_ASSERT(!globals.CanHost(&g_edicts[2]));
    game.clients[2].jass.removed = false;
    level.setup.map_flags = WC3_MAP_HOST_SAVES;
    FOR_LOOP(i, HTF_PLAYERS) T_ASSERT(!globals.CanHost(&g_edicts[i]));
    level.setup.map_flags = 0;
    FOR_LOOP(i, HTF_PLAYERS - 1) htf_info.players[i + 1].playerType = kPlayerTypeComputer;
    T_ASSERT(!globals.CanHost(&g_edicts[1])); /* one human's game: nobody plays on */
    htf_end();
}

/* The host's Quit Mission used to end the game for everybody. A script's EndGame still does. */
TEST(wc3_host_transfer, the_hosts_own_quit_hands_the_game_over) {
    htf_begin();
    G_ClientCommand(&g_edicts[0], 1, (cstring_t[]){ "menu_quit_game" });
    T_EQ(htf_action, SESSION_LEAVE_GAME);
    T_STREQ(htf_arg, "menu_game_ended");
    htf_action = SESSION_NONE;
    G_ClientCommand(&g_edicts[1], 1, (cstring_t[]){ "menu_quit_game" });
    T_EQ(htf_action, SESSION_LEAVE_CLIENT);
    G_RequestEndGame(false);
    T_EQ(htf_action, SESSION_MENU);
    T_STREQ(htf_arg, "menu_game_ended");
    htf_end();
}

/* The worlds stand still and dim until another machine has the game. */
TEST(wc3_host_transfer, everyone_reads_who_takes_over) {
    htf_begin();
    globals.HostTransfer(HOST_LEAVES, 1, 0);
    FOR_LOOP(i, HTF_PLAYERS) {
        T_STREQ(htf_line(i), "Anna is leaving. Ben takes over the game.");
        T_ASSERT(game.clients[i].ps.cinefade > 0);
    }
    globals.HostTransfer(HOST_STAYS, 0, 0);
    FOR_LOOP(i, HTF_PLAYERS) {
        T_STREQ(htf_line(i), "The game could not be handed over. It goes on here until Anna leaves.");
        T_FEQ(game.clients[i].ps.cinefade, 0, 0.001f);
    }
    globals.HostTransfer(HOST_TAKEN, 2, 0);
    T_STREQ(htf_line(1), "Cleo now hosts the game.");
    globals.HostTransfer(HOST_TAKEN, 1, 12);
    T_STREQ(htf_line(2), "Ben now hosts the game. It goes on from 12 seconds before the host was lost.");
    htf_end();
}

/* The next host runs the map's start before it reads the copy. What that removed, a Gold Mine under a random Undead
 * player's Haunted one, waited for the end of the first frame and took the unit of the copy in its place with it. */
TEST(wc3_host_transfer, the_maps_start_takes_nothing_from_the_loaded_game) {
    cstring_t const filename = Test_TempPath("host-transfer.bin");
    edict_t *unit;
    htf_begin();
    T_NOT_NULL(unit = htf_footman());
    if (unit) {
        T_ASSERT(globals.CopyGame(filename));
        G_DeferScriptUnitRemoval(unit);
        T_ASSERT(ReadGame(filename));
        T_ASSERT(!G_IsDeferredFree(unit));
        G_RunDeferredFrees();
        T_ASSERT(unit->inuse);
    }
    remove(filename);
    htf_end();
}

/* The host may leave between two frames, after a command that removed something. */
TEST(wc3_host_transfer, a_copy_holds_nothing_that_was_removed) {
    cstring_t const filename = Test_TempPath("host-transfer.bin");
    edict_t *unit;
    htf_begin();
    T_NOT_NULL(unit = htf_footman());
    if (unit) {
        G_DeferFreeEdict(unit);
        T_ASSERT(globals.CopyGame(filename));
        T_ASSERT(ReadGame(filename));
        T_ASSERT(!unit->inuse);
    }
    remove(filename);
    htf_end();
}

/* A player's pause and the Saving Game box dim the worlds, and neither is in a save: the loaded game stayed dark. */
TEST(wc3_host_transfer, a_game_saved_in_a_pause_loads_undimmed) {
    cstring_t const filename = Test_TempPath("host-transfer.bin");
    htf_begin();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    FOR_LOOP(i, HTF_PLAYERS) game.clients[i].ps.cinefade = WC3_PAUSE_DIM;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    FOR_LOOP(i, HTF_PLAYERS) T_FEQ(game.clients[i].ps.cinefade, 0, 0.001f);
    remove(filename);
    htf_end();
}

#endif
