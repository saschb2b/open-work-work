#ifdef BZ_TESTS
/*
 * t_change_level_missing.c - a won map's Continue whose next level is not there (#3240). Blizzard.j's CustomVictory
 * closes its dialog and calls ChangeLevel, which refused a map it could not find without a word: the game was over,
 * its dialog gone, and every player sat in it, behind the black fade of the map's ending. It ends like EndGame now.
 */
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
void G_TestResetScoreTransition(void);
bool G_ScoreTransitionPending(void);

static uint32_t clm_exits;
static char clm_target[MAX_PATHLEN];
static __typeof__(gi.RequestSession) clm_old_session;
static __typeof__(gi.ResolveMap) clm_old_resolve;

static bool clm_no_map(cstring_t map, string_t out, uint32_t size) { (void)map; (void)out; (void)size; return false; }
static void clm_session(sessionAction_t action, cstring_t arg) {
    T_EQ(action, SESSION_MENU);
    clm_exits++;
    snprintf(clm_target, sizeof(clm_target), "%s", arg);
}

static void clm_change(bool scores) {
    setup_test_world();
    G_TestResetScoreTransition();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    clm_old_session = gi.RequestSession, clm_old_resolve = gi.ResolveMap;
    gi.RequestSession = clm_session, gi.ResolveMap = clm_no_map;
    clm_exits = 0, clm_target[0] = '\0';
    G_RequestChangeLevel("Maps\\NoSuchMap.w3m", scores);
}

static void clm_end(void) {
    gi.RequestSession = clm_old_session, gi.ResolveMap = clm_old_resolve;
    G_TestResetScoreTransition();
}

TEST(wc3_change_level_missing, without_scores_the_game_returns_to_the_menu) {
    clm_change(false);
    T_EQ(clm_exits, 1u);
    T_STREQ(clm_target, "menu_game_ended");
    clm_end();
}

TEST(wc3_change_level_missing, with_scores_they_come_first) {
    clm_change(true);
    T_EQ(clm_exits, 0u);
    T_ASSERT(G_ScoreTransitionPending());
    clm_end();
}

#endif
