#ifdef BZ_TESTS
/*
 * t_score_replay_guests.c - a LAN guest keeps the game's replay (issue #948): 1.29.2's guest wrote its own
 * LastReplay.w3g when the game ended for it (measured with tools/oww.py retail --lan). Here only the host's server
 * records, every player's view in it, so once the replay has ended with the score screen the game sends it to every
 * player's machine (gi.SendStorage, which skips this machine's own clients), where it becomes LastReplay.owr.
 */
#include "shared/test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void G_TestResetScoreTransition(void);
void G_TestPresentScoreTransition(void);

static bool srg_finished;
static uint32_t srg_sends, srg_kind, srg_clients;
static char srg_name[64];
static __typeof__(gi.FinishReplay) srg_old_finish;
static __typeof__(gi.SendStorage) srg_old_send;
static __typeof__(gi.RequestSession) srg_old_session;

static bool srg_finish(void) { return srg_finished; }
static void srg_session(sessionAction_t action, cstring_t arg) { (void)action; (void)arg; }

static uint32_t srg_send(gameStorageKind_t kind, cstring_t name, uint32_t clients) {
    srg_sends++, srg_kind = kind, srg_clients = clients;
    snprintf(srg_name, sizeof(srg_name), "%s", name);
    return 1;
}

/* A game ended on the host with a guest in it (client 1), its score screen up; `finished`: the server recorded it. */
static void srg_present(bool finished) {
    T_ASSERT(game.max_clients >= 2);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    srg_old_finish = gi.FinishReplay, srg_old_send = gi.SendStorage, srg_old_session = gi.RequestSession;
    gi.FinishReplay = srg_finish, gi.SendStorage = srg_send, gi.RequestSession = srg_session;
    srg_finished = finished, srg_sends = srg_kind = srg_clients = 0, srg_name[0] = '\0';
    game.clients[0].connected = game.clients[1].connected = true;
    G_RequestChangeLevel("Maps\\Campaign\\Human03.w3m", true);
    G_TestPresentScoreTransition();
    G_TestResetScoreTransition();
    game.clients[1].connected = false;
    gi.FinishReplay = srg_old_finish, gi.SendStorage = srg_old_send, gi.RequestSession = srg_old_session;
}

TEST(wc3_score_replay_guests, the_replay_goes_to_every_players_machine) {
    srg_present(true);
    T_EQ(srg_sends, 1u);
    T_EQ(srg_kind, (uint32_t)GAME_STORAGE_REPLAY);
    T_STREQ(srg_name, "LastReplay");
    T_EQ(srg_clients, 0x3u);
}

/* Not recorded (sv_replay 0): there is no replay to send. */
TEST(wc3_score_replay_guests, an_unrecorded_game_sends_nothing) {
    srg_present(false);
    T_EQ(srg_sends, 0u);
}

#endif
