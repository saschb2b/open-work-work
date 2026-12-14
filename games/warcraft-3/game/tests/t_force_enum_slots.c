#ifdef BZ_TESTS
/* ForceEnumAllies and ForceEnumEnemies walk the players ForceEnumPlayers walks: the map's players whose slot is not
 * empty, never the neutrals, and they run the filter on each before they ask for the alliance. Measured 2026-12-14
 * with tools/parity/probes/force-enum-empty-slots.j on Lost Temple: four user slots, a human Player(0) and a computer
 * Player(1) allied, Player(2) and Player(3) empty. 1.29.2's GetPlayersEnemies(Player(0)) was empty, and both filters
 * ran twice. The engine took every player of the map, so BattleShips PRO 1.187, which counts the human players of
 * ForForce(GetPlayersAllies(Player(0))), counted its empty user slots too and paid a lone captain 2 gold a second,
 * not 5. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

TEST(wc3_force_enum_slots, allies_and_enemies_skip_empty_slots_and_neutrals) {
    mapPlayer_t slots[4] = {
        { .used = true, .playerType = kPlayerTypeHuman },
        { .used = true, .playerType = kPlayerTypeComputer },
        { .used = true, .playerType = kPlayerTypeNone }, /* an empty user slot allied with Player(0), as BSP's team */
        { .used = true, .playerType = kPlayerTypeNone }, /* an empty enemy slot */
    };
    bool ok;

    setup_test_world();
    FOR_LOOP(i, 4) game.clients[i].mapplayer = slots + i;
    game.clients[1].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    ok = run_test_jass(
        "globals\n"
        "    integer calls = 0\n"
        "    integer humans = 0\n"
        "    integer members = 0\n"
        "endglobals\n"
        "function Count takes nothing returns boolean\n"
        "    set calls = calls + 1\n"
        "    return true\n"
        "endfunction\n"
        "function CountHuman takes nothing returns nothing\n"
        "    if GetPlayerController(GetEnumPlayer()) == MAP_CONTROL_USER then\n"
        "        set humans = humans + 1\n"
        "    endif\n"
        "endfunction\n"
        "function CountMember takes nothing returns nothing\n"
        "    set members = members + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local force f = CreateForce()\n"
        "    call SetPlayerAllianceStateAllyBJ(Player(0), Player(1), true)\n"
        "    call SetPlayerAllianceStateAllyBJ(Player(1), Player(0), true)\n"
        "    call SetPlayerAllianceStateAllyBJ(Player(0), Player(2), true)\n"
        "    call SetPlayerAllianceStateAllyBJ(Player(2), Player(0), true)\n"
        "    call ForceEnumAllies(f, Player(0), Condition(function Count))\n"
        "    call BJassAssert(IsPlayerInForce(Player(0), f) and IsPlayerInForce(Player(1), f), \"the allies in the game\")\n"
        "    call BJassAssert(not IsPlayerInForce(Player(2), f), \"an empty allied slot is not taken\")\n"
        "    call BJassAssert(calls == 2, \"the allies' filter runs on the two players in the game\")\n"
        "    set f = CreateForce()\n"
        "    set calls = 0\n"
        "    call ForceEnumEnemies(f, Player(0), Condition(function Count))\n"
        "    call ForForce(f, function CountMember)\n"
        "    call BJassAssert(members == 0, \"no empty slot or neutral is an enemy\")\n"
        "    call BJassAssert(calls == 2, \"the enemies' filter runs on the same two players\")\n"
        "    set f = CreateForce()\n"
        "    call ForceEnumAllies(f, Player(0), null)\n" /* Blizzard.j's GetPlayersAllies */
        "    call ForForce(f, function CountHuman)\n"
        "    call BJassAssert(humans == 1, \"BattleShips PRO counts one human captain\")\n"
        "endfunction\n");
    FOR_LOOP(i, 4) game.clients[i].mapplayer = NULL;
    game.clients[1].jass.controller = 0;
    T_ASSERT(ok);
}

#endif
