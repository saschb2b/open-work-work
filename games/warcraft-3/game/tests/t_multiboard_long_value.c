/*
 * t_multiboard_long_value.c -- a multiboard cell keeps the whole value the script set. Battleships X v2.7 colours each
 * letter of its Vote-Board labels (|c00rrggbbX|r, 13 bytes a letter), so "Accelerated" is 119 bytes; 1.29.2 drew it
 * whole, ours kept 95 bytes and drew "Accelerat". Probe mbv3.w3m (2026-12-13): 1.29.2 drew a 26-letter gradient
 * (338 bytes) and "END" after 8, 20, 41 and 84 "|cffffffff|r" (101 to 1015 bytes) in full; ours drew "ABCDEFG" and a
 * stray "|" where the cut split a colour code.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define MLV_PADS 84 // "|cffffffff|r" codes before "END1015": the probe's longest row, 1015 bytes

TEST(wc3_multiboard_long_value, a_cell_keeps_a_value_of_1015_bytes) {
    static char const accel[] = "|c00017FFFAc|r|c002C92FAce|r|c0057A5F6l|r|c006DAFF3e|r|c0082B9F1r|r|c0098C2EFa|r"
                                "|c00ADCCEDt|r|c00C3D5EAe|r|c00D8DFE8d|r";
    static char longest[MLV_PADS * 12 + 8], src[4096];
    player_t *saved = currentplayer;
    multiboard_t *board;
    longest[0] = '\0';
    FOR_LOOP(i, MLV_PADS) strlcat(longest, "|cffffffff|r", sizeof(longest));
    strlcat(longest, "END1015", sizeof(longest));
    T_EQ(strlen(longest), 1015u);
    setup_test_world();
    currentplayer = NULL;
    snprintf(src, sizeof(src),
             "globals\n  multiboard mb = null\nendglobals\n"
             "function main takes nothing returns nothing\n"
             "  set mb = CreateMultiboard()\n"
             "  call MultiboardSetRowCount(mb, 2)\n"
             "  call MultiboardSetColumnCount(mb, 2)\n"
             "  call MultiboardSetItemsValue(mb, \"%s\")\n"
             "  call MultiboardSetItemValue(MultiboardGetItem(mb, 0, 0), \"%s\")\n"
             "endfunction\n", longest, accel);
    T_ASSERT(run_test_jass(src));
    board = &level.multiboards[0];
    T_ASSERT(board->inuse);
    T_STREQ(G_MultiboardCell(board, 0, 0)->value, accel);
    T_STREQ(G_MultiboardCell(board, 1, 1)->value, longest);
    currentplayer = saved;
}

#endif
