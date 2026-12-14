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
    mapPlayer_t human = { .used = true, .playerType = kPlayerTypeHuman }; /* the walk skips an empty slot */
    bool ok;

    reset_entities(); setup_test_world();
    T_ASSERT(G_PlayerInMap(0));
    game.clients[0].mapplayer = &human;
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local force allies = CreateForce()\n"
        "    local force enemies = CreateForce()\n"
        "    call ForceEnumAllies(allies, Player(0), null)\n"
        "    call ForceEnumEnemies(enemies, Player(0), null)\n"
        "    call BJassAssert(IsPlayerInForce(Player(0), allies), \"Player 0 is in its allies\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(0), enemies), \"Player 0 is not in its enemies\")\n"
        /* 1.29.2 walks no neutral in either (probe force-enum-empty-slots.j, t_force_enum_slots.c) */
        "    call BJassAssert(not IsPlayerInForce(Player(24), enemies), \"creeps are not walked\")\n"
        "endfunction\n");
    game.clients[0].mapplayer = NULL;
    T_ASSERT(ok);
}

#endif
