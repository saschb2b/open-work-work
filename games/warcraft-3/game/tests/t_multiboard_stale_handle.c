#ifdef BZ_TESTS
/* A destroyed multiboard's handle names the destroyed board, on which the natives do nothing, also once another board
 * takes its slot. BattleShips PRO 1.187 destroys its vote board when the vote ends and creates the kill board; the vote
 * thread's countdown still writes to the old handle and ends with MultiboardSetRowCount(udg_VoteBoard, 10). 1.29.2
 * showed the kill board's 11 rows (WorldEdit, Player 4 to 12); here the stale handle named the new board, which kept
 * 10 rows and lost Player 12's. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

TEST(wc3_multiboard_stale_handle, a_destroyed_boards_handle_leaves_the_next_board_alone) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    multiboard vote\n"
        "    multiboard kills\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set vote = CreateMultiboard()\n"
        "    call MultiboardSetRowCount(vote, 11)\n"
        "    call DestroyMultiboard(vote)\n"
        "    call MultiboardClear(vote)\n"
        "    set kills = CreateMultiboard()\n"
        "    call MultiboardSetRowCount(kills, 11)\n"
        "    call MultiboardSetColumnCount(kills, 4)\n"
        "    call MultiboardSetTitleText(kills, \"Battle Ships\")\n"
        "    call MultiboardSetRowCount(vote, 10)\n"
        "    call MultiboardSetTitleText(vote, \"Vote-Board\")\n"
        "    call BJassAssert(MultiboardGetRowCount(kills) == 11, \"the old handle leaves the new board's rows\")\n"
        "    call BJassAssert(MultiboardGetTitleText(kills) == \"Battle Ships\", \"and its title\")\n"
        "    call BJassAssert(MultiboardGetRowCount(vote) == 0, \"the destroyed board has no rows\")\n"
        "    call BJassAssert(vote != kills, \"two boards\")\n"
        "endfunction\n"));
}

#endif
