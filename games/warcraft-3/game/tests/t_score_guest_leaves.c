#ifdef BZ_TESTS
/*
 * t_score_guest_leaves.c - OK on the score screen of a LAN game (#3240). The first OK of any player ended the session
 * for all: a guest threw the host out of its scores, and a second player's OK found no score screen any more, so that
 * player's screen stayed black for as long as the host waited. A guest's OK now takes that guest alone out of the
 * game, at once; the host's OK still ends it for everyone who is left.
 */
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
void G_TestResetScoreTransition(void);
void G_TestPresentScoreTransition(void);

static uint32_t sgl_leaves, sgl_exits, sgl_left;
static mapInfo_t sgl_map;
static mapInfo_t const *sgl_old_map;
static __typeof__(gi.RequestSession) sgl_old_session;
static __typeof__(gi.ClientIsLocal) sgl_old_local;
static __typeof__(gi.FinishReplay) sgl_old_finish;

static bool sgl_host_only(edict_t *ent) { return ent == &g_edicts[0]; }
static bool sgl_no_replay(void) { return false; }
/* The server's part of SESSION_LEAVE_CLIENT: the connection is gone when the request returns. */
static void sgl_session(sessionAction_t action, cstring_t arg) {
    if (action != SESSION_LEAVE_CLIENT) { sgl_exits++; return; }
    sgl_leaves++, sgl_left = (uint32_t)strtoul(arg, NULL, 10);
    globals.ClientDisconnect(&g_edicts[sgl_left]);
}

/* The running game ends for a LAN test of the engine's (tests/test_map_launch_lan_loss.c): a multiplayer game whose score
 * screen is up. The fixture data has no score screen to show, so that test sends the window itself. */
void G_TestEndLanGame(void) {
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, 2) map->players[i].used = true, map->players[i].playerType = kPlayerTypeHuman;
    G_RequestEndGame(true);
    G_TestPresentScoreTransition();
}

/* A game of a host and `guests` guests that has just ended with its score screen. */
static void sgl_scores(uint32_t guests) {
    setup_test_world();
    G_TestResetScoreTransition();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    sgl_old_map = level.mapinfo, level.mapinfo = memset(&sgl_map, 0, sizeof(sgl_map));
    FOR_LOOP(i, 3) sgl_map.players[i].used = true, sgl_map.players[i].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, game.max_clients) {
        game.clients[i].connected = i <= guests;
        game.clients[i].ps.number = i;
        g_edicts[i].client = game.clients + i, g_edicts[i].s.number = i;
    }
    sgl_old_session = gi.RequestSession, sgl_old_local = gi.ClientIsLocal, sgl_old_finish = gi.FinishReplay;
    gi.RequestSession = sgl_session, gi.ClientIsLocal = sgl_host_only, gi.FinishReplay = sgl_no_replay;
    sgl_leaves = sgl_exits = 0, sgl_left = MAX_CLIENTS;
    G_RequestEndGame(true);
    G_TestPresentScoreTransition();
}

static void sgl_end(void) {
    gi.RequestSession = sgl_old_session, gi.ClientIsLocal = sgl_old_local, gi.FinishReplay = sgl_old_finish;
    G_TestResetScoreTransition();
    level.mapinfo = sgl_old_map;
    FOR_LOOP(i, game.max_clients) game.clients[i].connected = false;
}

TEST(wc3_score_guest_leaves, every_guests_ok_takes_that_guest_out_and_the_host_ends_the_game) {
    T_ASSERT(game.max_clients >= 3);
    sgl_scores(2);
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[1]) && G_ScoreTransitionAwaiting(&g_edicts[2]));
    G_ScoreTransitionContinue(&g_edicts[1]);
    T_EQ(sgl_leaves, 1u); T_EQ(sgl_left, 1u); T_EQ(sgl_exits, 0u);
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[0])); /* the host still reads its scores */
    G_ScoreTransitionContinue(&g_edicts[2]); /* the second OK counts like the first */
    T_EQ(sgl_leaves, 2u); T_EQ(sgl_left, 2u); T_EQ(sgl_exits, 0u);
    G_ScoreTransitionContinue(&g_edicts[0]);
    T_EQ(sgl_leaves, 2u); T_EQ(sgl_exits, 1u);
    sgl_end();
}

TEST(wc3_score_guest_leaves, the_hosts_ok_ends_the_game_for_all) {
    sgl_scores(2);
    G_ScoreTransitionContinue(&g_edicts[0]);
    T_EQ(sgl_leaves, 0u); T_EQ(sgl_exits, 1u);
    sgl_end();
}

/* A dedicated server has no player of its own: the last guest to leave ends the game. */
TEST(wc3_score_guest_leaves, the_last_guests_ok_ends_a_game_without_a_host_player) {
    sgl_scores(1);
    game.clients[0].connected = false;
    G_ScoreTransitionContinue(&g_edicts[1]);
    T_EQ(sgl_leaves, 1u); T_EQ(sgl_exits, 1u);
    sgl_end();
}

#endif
