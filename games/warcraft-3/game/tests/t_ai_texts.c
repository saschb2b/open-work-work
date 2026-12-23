#ifdef BZ_TESTS

/* The natives that return a text, asked by a computer's own script (test_ai_texts.ai). 1.29.2 adds that text to the string
 * table of the map's script and returns its number there, and the computer's script reads that number in its own table: it
 * gets another text, which breaks AMAI (#3393, docs/games/warcraft-3/player-ai.md, "Texts from natives"). Here too each
 * script has its own VM. */

#include "t_utils.h"

/* The map's script starts the computer's, which runs to its first Sleep before StartCampaignAI returns. The list of
 * wrong natives comes back as a text the computer's script joined. */
TEST(wc3_ai_texts, a_computers_script_gets_the_right_texts) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerName(Player(2), \"Anna\")\n"
        "  call StartCampaignAI(Player(2), \"test_ai_texts.ai\")\n"
        "  call BJassAssert(GetPlayerName(Player(2)) == \"wrong:\", GetPlayerName(Player(2)))\n"
        "endfunction\n"));
}

#endif
