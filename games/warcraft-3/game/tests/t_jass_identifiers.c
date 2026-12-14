#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);

/* A missing event used to look like a registration that never fired. Check even uncalled functions before main. */
TEST(wc3_jass_identifiers, missing_event_stops_the_script_at_load) {
    setup_test_world();
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 23;
    T_ASSERT(!run_test_jass(
        "function register takes trigger t returns nothing\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_NOT_DECLARED_ANYWHERE, null)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 76)\n"
        "endfunction\n"));
    T_ASSERT(jass_rterror_pending(level.vm));
    T_STREQ(jass_rterror_message(level.vm), "war3map.j:2 UNDECLARED_IDENTIFIER EVENT_NOT_DECLARED_ANYWHERE");
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 23);
}

TEST(wc3_jass_identifiers, globals_and_calls_require_declarations) {
    setup_test_world();
    T_ASSERT(run_test_jass_error(
        "globals\n  integer n = missingGlobal\nendglobals\n"
        "function main takes nothing returns nothing\nendfunction\n",
        "war3map.j:2 UNDECLARED_IDENTIFIER missingGlobal"));
    T_ASSERT(run_test_jass_error(
        "function main takes nothing returns nothing\n  call MissingCall()\nendfunction\n",
        "war3map.j:2 UNDECLARED_IDENTIFIER MissingCall"));
    T_ASSERT(run_test_jass(
        "globals\n  integer n = 2\nendglobals\n"
        "function add takes integer x returns integer\n  return x + n\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer result = add(3)\n"
        "  call BJassAssert(result == 5, \"declared names\")\n"
        "endfunction\n"));
}
#endif
