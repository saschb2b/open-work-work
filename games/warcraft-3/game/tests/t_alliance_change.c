#ifdef BZ_TESTS
/* Sweep of #3073: TriggerRegisterPlayerAllianceChange was refused. 1.29.2 runs its trigger inside SetPlayerAlliance,
 * measured with tools/parity/probes/rescue-events.j (docs/games/warcraft-3/trigger-events.md#alliance-changes). */
#include "../g_local.h"
#include "t_utils.h"

static char const alct_script[] =
    "globals\n"
    "  string alct_log = \"\"\n"
    "  alliancetype alct_passive = null\n"
    "  alliancetype alct_vision = null\n"
    "endglobals\n"
    "function alct_ran takes nothing returns nothing\n"
    "  set alct_log = alct_log + \"ran\"\n"
    "  if GetTriggerPlayer() != null then\n"
    "    set alct_log = alct_log + \" with a player\"\n"
    "  endif\n"
    "  if GetPlayerAlliance(Player(1), Player(2), alct_passive) then\n"
    "    set alct_log = alct_log + \" on\"\n"
    "  endif\n"
    "  set alct_log = alct_log + \"|\"\n"
    "endfunction\n"
    "function alct_set takes integer from, integer to, alliancetype kind, boolean on returns nothing\n"
    "  call SetPlayerAlliance(Player(from), Player(to), kind, on)\n"
    "  set alct_log = alct_log + \"back|\"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set alct_passive = ConvertAllianceType(0)\n"
    "  set alct_vision = ConvertAllianceType(5)\n"
    "  call BJassAssert(TriggerRegisterPlayerAllianceChange(t, Player(1), alct_passive) != null, \"registers\")\n"
    "  call TriggerAddAction(t, function alct_ran)\n"
    "  call alct_set(1, 2, alct_passive, true)\n"
    "  call alct_set(1, 2, alct_passive, true)\n"
    "  call alct_set(1, 2, alct_passive, false)\n"
    "  call alct_set(2, 1, alct_passive, true)\n"
    "  call alct_set(1, 0, alct_passive, true)\n"
    "  call alct_set(1, 2, alct_vision, true)\n"
    "  call TriggerRegisterPlayerAllianceChange(t, Player(1), alct_vision)\n"
    "  call alct_set(1, 1, alct_vision, true)\n"
    "  call BJassAssert(alct_log == \"ran on|back|back|ran|back|back|ran|back|back|back|\", alct_log)\n"
    "endfunction\n";

TEST(wc3_alliance_change, the_trigger_runs_inside_the_native_for_the_players_own_setting) {
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(alct_script));
}
#endif
