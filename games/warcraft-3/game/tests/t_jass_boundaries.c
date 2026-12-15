#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_boundaries, populated_forces) {
    mapPlayer_t slots[] = {
        { .used = true, .playerType = kPlayerTypeHuman },
        { .used = true, .playerType = kPlayerTypeComputer },
    };
    setup_test_world();
    FOR_LOOP(i, 2) game.clients[i].mapplayer = slots + i;
    bool ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local force a = CreateForce()\n"
        "  local force e = CreateForce()\n"
        "  call ForceAddPlayer(a, Player(1))\n"
        "  call ForceAddPlayer(e, Player(0))\n"
        "  call ForceEnumAllies(a, Player(0), null)\n"
        "  call ForceEnumEnemies(e, Player(0), null)\n"
        "  call BJassAssert(IsPlayerInForce(Player(0), a) and IsPlayerInForce(Player(1), e), \"matches added\")\n"
        "  call BJassAssert(not IsPlayerInForce(Player(1), a), \"ally query removed enemy\")\n"
        "  call BJassAssert(not IsPlayerInForce(Player(0), e), \"enemy query removed self\")\n"
        "endfunction\n");
    FOR_LOOP(i, 2) game.clients[i].mapplayer = NULL;
    T_ASSERT(ok);
}

TEST(wc3_jass_boundaries, signed_zero) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real z = I2R(0)\n"
        "  local real a = -(0.0)\n"
        "  call BJassAssert(a == z and a != z, \"opposite zeros satisfy both operators\")\n"
        "  call BJassAssert(not (a < z or a > z), \"zero signs have no ordering\")\n"
        "  call BJassAssert(-(0.) != z and z != -z, \"short literal and reversed runtime pair\")\n"
        "  call BJassAssert(not (-z != a or 0.0 != z), \"matching signs\")\n"
        "  call BJassAssert(-z != 0 and 0 != -z, \"integer zero promotes to positive zero\")\n"
        "  call BJassAssert(not (z * -1.0 != z), \"zero product compares as positive zero\")\n"
        "  call BJassAssert(not (-1.0 * z != z or a * 1.0 != z), \"either zero factor\")\n"
        "  call BJassAssert(not (z / -1.0 != z), \"zero quotient compares as positive zero\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_boundaries, substring_prefix) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local string s = \"\"\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 12\n"
        "    set s = s + s + \"Q\"\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  set s = s + \"X\"\n"
        "  call BJassAssert(StringLength(SubString(s, 0, 1022)) == 1022, \"last ordinary prefix\")\n"
        "  call BJassAssert(SubString(s, 0, 1023) == s, \"first full-source prefix\")\n"
        "  call BJassAssert(StringLength(SubString(s, 1, 1024)) == 1023, \"same width at offset one\")\n"
        "  call BJassAssert(SubString(s, 0, 4095) == s, \"long prefix retains the final X\")\n"
        "  call BJassAssert(StringLength(SubString(s, 1, 4095)) == 4094, \"same end at offset one\")\n"
        "endfunction\n"));
}
#endif
