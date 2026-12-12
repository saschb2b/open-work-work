#ifdef BZ_TESTS
/* ForceEnumAllies counts a player among its own allies and ForceEnumEnemies never lists it, as IsPlayerAlly and
 * IsPlayerEnemy already do. Cube Defense 5.2 hands the starting gold to ForForce(GetPlayersAllies(Player(0))); the
 * alliance table has no entry for a player and itself, so the host was left out and started the game with 0 gold. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

TEST(wc3_force_enum, allies_include_the_player_and_enemies_exclude_it) {
    reset_entities(); setup_test_world();
    T_ASSERT(G_PlayerInMap(0));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local force allies = CreateForce()\n"
        "    local force enemies = CreateForce()\n"
        "    call ForceEnumAllies(allies, Player(0), null)\n"
        "    call ForceEnumEnemies(enemies, Player(0), null)\n"
        "    call BJassAssert(IsPlayerInForce(Player(0), allies), \"Player 0 is in its allies\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(0), enemies), \"Player 0 is not in its enemies\")\n"
        "    call BJassAssert(IsPlayerInForce(Player(12), enemies), \"creeps stay enemies\")\n"
        "endfunction\n"));
}

#endif
