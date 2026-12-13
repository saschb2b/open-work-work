#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/score_screen_table.h"

bool run_test_jass(cstring_t src);
void G_TestPresentScoreTransition(void);
void G_TestResetScoreTransition(void);

static bool overview_no_replay(void) { return false; }

static void overview_order(wc3ScoreSnapshot_t const *snapshot, uint32_t tab, uint32_t const expected[5]) {
    uint8_t order[MAX_PLAYERS];
    wc3ScoreView_t const *view = G_ScoreViewer(g_edicts, NULL);
    T_NOT_NULL(view);
    WC3_ScoreOrderedPlayers(snapshot, tab, view, order);
    FOR_LOOP(i, 5) T_EQ(snapshot->players[order[i]].number, expected[i]);
}

/* Monolith: players 4 and 6 gathered gold and player 7 has one Paladin. Equal scores keep slot order. */
TEST(wc3_overview_order, total_first_repeated_headers_and_independent_tabs) {
    static uint32_t const total[] = { 6, 4, 7, 0, 5 }, unit[] = { 7, 0, 4, 5, 6 };
    static uint32_t const teams[] = { 6, 0, 7, 4, 5 }, slots[] = { 0, 4, 5, 6, 7 };
    static uint32_t const team[] = { 2, 5, 5, 0, 2 };
    wc3ScoreSnapshot_t snapshot = { .count = 5 };
    FOR_LOOP(i, 5) {
        snapshot.players[i].number = slots[i];
        snapshot.players[i].team = team[i];
    }
    snapshot.players[1].values[WC3_PLAYER_SCORE_TOTAL] = 1000;
    snapshot.players[3].values[WC3_PLAYER_SCORE_TOTAL] = 5000;
    snapshot.players[4].values[WC3_PLAYER_SCORE_TOTAL] = 525;
    snapshot.players[4].values[WC3_PLAYER_SCORE_UNIT_TOTAL] = 525;
    snapshot.players[3].values[WC3_PLAYER_SCORE_GOLD_MINED_TOTAL] = 5000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    __typeof__(gi.FinishReplay) finish = gi.FinishReplay;
    gi.FinishReplay = overview_no_replay;
    G_RequestChangeLevel("Maps\\Campaign\\Human03.w3m", true);
    G_TestPresentScoreTransition();
    gi.FinishReplay = finish;
    overview_order(&snapshot, 0, total);
    G_ScoreTransitionSort(g_edicts, 3);
    overview_order(&snapshot, 0, total);
    G_ScoreTransitionSort(g_edicts, 0);
    overview_order(&snapshot, 0, unit);
    G_ScoreTransitionSort(g_edicts, 0);
    overview_order(&snapshot, 0, unit);
    G_ScoreTransitionSelectTab(g_edicts, 3);
    G_ScoreTransitionSort(g_edicts, 1);
    overview_order(&snapshot, 3, slots);
    G_ScoreTransitionSelectTab(g_edicts, 0);
    overview_order(&snapshot, 0, unit);
    G_ScoreTransitionToggleTeams(g_edicts);
    overview_order(&snapshot, 0, teams);
    G_ScoreTransitionToggleTeams(g_edicts);
    overview_order(&snapshot, 0, teams);
    G_ScoreTransitionSort(g_edicts, 3);
    overview_order(&snapshot, 0, total);
    G_ScoreTransitionSelectTab(g_edicts, 3);
    overview_order(&snapshot, 3, slots);
    G_TestResetScoreTransition();
}
#endif
