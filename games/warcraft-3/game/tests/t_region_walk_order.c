#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_region_walk, simultaneous_enter_actions) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string trace = \"\"\n"
        "  string visits = \"\"\n"
        "endglobals\n"
        "function Record takes nothing returns boolean\n"
        "  set visits = visits + I2S(GetUnitUserData(GetFilterUnit()))\n"
        "  return true\n"
        "endfunction\n"
        "function First takes nothing returns nothing\n"
        "  set trace = trace + \"A\" + I2S(GetUnitUserData(GetEnteringUnit()))\n"
        "endfunction\n"
        "function Second takes nothing returns nothing\n"
        "  set trace = trace + \"B\" + I2S(GetUnitUserData(GetEnteringUnit()))\n"
        "endfunction\n"
        "function Walker takes integer tag, real y returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 32., y, 0.)\n"
        "  call SetUnitUserData(u, tag)\n"
        "  call BJassAssert(IssuePointOrder(u, \"move\", 732., y), \"move accepted\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger a = CreateTrigger()\n"
        "  local trigger b = CreateTrigger()\n"
        "  local region r = CreateRegion()\n"
        "  call RegionAddRect(r, Rect(232., -600., 532., -150.))\n"
        "  call TriggerRegisterEnterRegion(a, r, Filter(function Record))\n"
        "  call TriggerRegisterEnterRegion(b, r, null)\n"
        "  call TriggerAddAction(a, function First)\n"
        "  call TriggerAddAction(b, function Second)\n"
        "  call Walker(1, -512.)\n"
        "  call Walker(2, -256.)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(visits == \"12\" or visits == \"21\", \"filter visits \" + visits)\n"
        "  if visits == \"12\" then\n"
        "    call BJassAssert(trace == \"A1A2B1B2\", \"enter order \" + trace)\n"
        "  else\n"
        "    call BJassAssert(trace == \"A2A1B2B1\", \"enter order \" + trace)\n"
        "  endif\n"
        "  set trace = \"\"\n"
        "  call Walker(3, -512.)\n"
        "endfunction\n"
        "function Stagger takes nothing returns nothing\n"
        "  call Walker(4, -256.)\n"
        "endfunction\n"
        "function VerifySeparate takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"A3B3A4B4\", \"separate crossings \" + trace)\n"
        "endfunction\n"));
    FOR_LOOP(i, 20) globals.RunFrame();
    jass_callbyname(level.vm, "Verify", false);
    FOR_LOOP(i, 5) globals.RunFrame();
    jass_callbyname(level.vm, "Stagger", false);
    FOR_LOOP(i, 20) globals.RunFrame();
    jass_callbyname(level.vm, "VerifySeparate", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
