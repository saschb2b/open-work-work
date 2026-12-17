#ifdef BZ_TESTS
#include "t_utils.h"

/* #2015, jass-regions.j translated west by 768. At speed 270 the 24th movement
 * update reaches x=226.4. The end of the server frame would be x=248. */
TEST(wc3_region_walk, crossing_position) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit array walker\n"
        "  integer entries = 0\n"
        "  integer leaves = 0\n"
        "endglobals\n"
        "function Check takes unit u returns nothing\n"
        "  local real x = GetUnitX(u)\n"
        "  call BJassAssert(x > 226.3 and x < 226.5, \"crossing x \" + R2S(x))\n"
        "endfunction\n"
        "function Visit takes nothing returns boolean\n"
        "  call Check(GetFilterUnit())\n"
        "  return true\n"
        "endfunction\n"
        "function Enter takes nothing returns nothing\n"
        "  local unit u = GetEnteringUnit()\n"
        "  call Check(u)\n"
        "  set entries = entries + 1\n"
        "  if u == walker[1] then\n"
        "    call IssueImmediateOrder(u, \"stop\")\n"
        "  elseif u == walker[2] then\n"
        "    call SetUnitPosition(u, 32., -256.)\n"
        "    call IssueImmediateOrder(u, \"stop\")\n"
        "  elseif u == walker[4] or u == walker[6] then\n"
        "    call IssuePointOrder(u, \"move\", 32., -384.)\n"
        "  endif\n"
        "endfunction\n"
        "function Leave takes nothing returns nothing\n"
        "  local real x = GetUnitX(GetLeavingUnit())\n"
        "  set leaves = leaves + 1\n"
        "  if GetLeavingUnit() == walker[3] then\n"
        "    call BJassAssert(x >= 544. and x < 552.1, \"leave x \" + R2S(x))\n"
        "  endif\n"
        "endfunction\n"
        "function Walk takes integer i, real y returns nothing\n"
        "  set walker[i] = CreateUnit(Player(0), 'hfoo', 32., y, 0.)\n"
        "  if i > 4 then\n"
        "    call IssuePointOrder(walker[i], \"attack\", 732., y)\n"
        "  else\n"
        "    call IssuePointOrder(walker[i], \"move\", 732., y)\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger a = CreateTrigger()\n"
        "  local trigger b = CreateTrigger()\n"
        "  local region r = CreateRegion()\n"
        "  call RegionAddRect(r, Rect(232., -820., 532., -50.))\n"
        "  call TriggerRegisterEnterRegion(a, r, Filter(function Visit))\n"
        "  call TriggerRegisterLeaveRegion(b, r, null)\n"
        "  call TriggerAddAction(a, function Enter)\n"
        "  call TriggerAddAction(b, function Leave)\n"
        "  call Walk(1, -512.)\n"
        "  call Walk(2, -256.)\n"
        "  call Walk(3, -128.)\n"
        "  call Walk(4, -384.)\n"
        "  call Walk(5, -640.)\n"
        "  call Walk(6, -768.)\n"
        "endfunction\n"
        "function AtEntry takes nothing returns nothing\n"
        "  call Check(walker[4])\n"
        "  call BJassAssert(GetUnitX(walker[3]) == 248., \"continued walk\")\n"
        "  call Check(walker[6])\n"
        "  call BJassAssert(GetUnitX(walker[5]) == 248., \"continued attack move\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call Check(walker[1])\n"
        "  call BJassAssert(GetUnitX(walker[2]) == 32., \"teleport\")\n"
        "  call BJassAssert(entries == 6 and leaves == 5, \"event counts\")\n"
        "endfunction\n"));
    FOR_LOOP(i, 25) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (i == 7 && !jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "AtEntry", false);
        if (jass_rterror_pending(level.vm)) break;
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
