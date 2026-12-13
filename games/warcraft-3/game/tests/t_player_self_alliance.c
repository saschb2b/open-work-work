#ifdef BZ_TESTS
/* A player is its own ally and never its own enemy. Element TD 3.0 gives a builder only to the players for whom
 * IsPlayerAlly(p, Player(0)) holds, so the host (Player 0) must be allied with itself; the alliance table has no
 * entry for a player and itself, and the host got no builder and was defeated as soon as the vote ended. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

TEST(wc3_custom_maps, a_player_is_its_own_ally) {
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call BJassAssert(IsPlayerAlly(Player(0), Player(0)), \"Player 0 is its own ally\")\n"
        "    call BJassAssert(IsPlayerAlly(Player(5), Player(5)), \"Player 5 is its own ally\")\n"
        "    call BJassAssert(not IsPlayerEnemy(Player(0), Player(0)), \"Player 0 is not its own enemy\")\n"
        "    call BJassAssert(IsPlayerEnemy(Player(0), Player(24)), \"creeps stay enemies\")\n" /* Neutral Hostile on every map (#899) */
        "endfunction\n"));
}

#endif
