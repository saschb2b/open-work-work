/*
 * t_leaderboard_tie_order.c -- the order 1.29.2 gives tied leaderboard rows. Probes lb.w3m and lb2.w3m (BootyBay)
 * built ten boards with LeaderboardAddItemBJ for Players 1-6 labelled A-F and sorted them with LeaderboardSortItemsBJ
 * by value; the expected strings below are the row orders retail showed. Retail does not keep tied rows in the order
 * they were added: five tied rows A-E come out B C D E A, in either direction. Cube Defense adds the player's row and
 * then a "Round" row, both 0, and sorts descending: retail shows Round first, ours showed the player's row first.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(char const *source);

typedef struct {
    char const *values; // one digit per row A-F, in the order the rows are added
    bool asc;
    char const *order;  // the labels from top to bottom in 1.29.2
} lbTieCase_t;

static lbTieCase_t const lb_tie_cases[] = {
    { "01010", false, "BDCEA" },
    { "01010", true, "ECADB" },
    { "00000", false, "BCDEA" },
    { "00000", true, "BCDEA" },
    { "011000", true, "FEDACB" },
    { "000111", false, "EDFCBA" },
    { "000011", false, "EFDCBA" },
    { "201210", false, "DACEFB" },
    { "120021", true, "CDFAEB" },
    { "021102", true, "EADCFB" },
    { "00", false, "BA" },
};

static void lb_tie_check(lbTieCase_t const *c) {
    char src[2048], adds[1024] = "", got[8] = "";
    for (int i = 0; c->values[i]; i++) {
        char line[96];
        snprintf(line, sizeof line, "  call LeaderboardAddItem(lb, \"%c\", %c, Player(%d))\n", 'A' + i, c->values[i], i);
        strlcat(adds, line, sizeof adds);
    }
    /* The natives LeaderboardAddItemBJ and LeaderboardSortItemsBJ (SORTBYVALUE) call; the test VM has no Blizzard.j. */
    snprintf(src, sizeof src, "globals\n  leaderboard lb = null\nendglobals\nfunction main takes nothing returns nothing\n  set lb = CreateLeaderboard()\n%s  call LeaderboardSortItemsByValue(lb, %s)\nendfunction\n", adds, c->asc ? "true" : "false");
    T_ASSERT(run_test_jass(src));
    FOR_LOOP(b, ARRAY_COUNT(level.leaderboards)) {
        leaderboard_t *board = level.leaderboards[b];
        if (!board || !board->inuse) continue;
        FOR_LOOP(i, board->item_count) got[i] = board->items[i].label[0];
        G_FreeLeaderboard(board); /* setup_test_world keeps boards: the next case must find only its own */
    }
    T_STREQ(got, c->order);
}

TEST(wc3_leaderboard_tie_order, tied_rows_take_the_order_1_29_2_shows) {
    player_t *saved = currentplayer;
    FOR_LOOP(i, sizeof lb_tie_cases / sizeof lb_tie_cases[0]) {
        setup_test_world();
        currentplayer = NULL;
        lb_tie_check(&lb_tie_cases[i]);
    }
    currentplayer = saved;
}

#endif
