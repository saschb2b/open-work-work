#ifndef T_EVENT_LOG_H
#define T_EVENT_LOG_H
#ifdef BZ_TESTS
#include "t_utils.h"

/* A test script's log of what player 0's units tell a map, in the order its triggers hear it. EVENT_LOG_JASS opens the
 * script; `main` names the units p, q and r and calls log_start, and log_saw compares the log since the last look.
 * An entry is a unit, a colon and what it told: an order's name (and > its target), H, C, E, F or N for a spell's
 * CHANNEL, CAST, EFFECT, FINISH and ENDCAST with the unit they name, T+, Tx or T- for a training begun, cancelled or
 * done, "dead" with the killer, "in" as a new unit enters the map. 0 is no unit. `others_` is JASS that returns the
 * name of any other unit `u`. */
#define EVENT_LOG_JASS(others_) \
    "globals\n" \
    "  unit p = null\n" \
    "  unit q = null\n" \
    "  unit r = null\n" \
    "  string seen = \"\"\n" \
    "endglobals\n" \
    "function log_name takes unit u returns string\n" \
    "  if u == null then\n" \
    "    return \"0\"\n" \
    "  elseif u == p then\n" \
    "    return \"p\"\n" \
    "  elseif u == q then\n" \
    "    return \"q\"\n" \
    "  elseif u == r then\n" \
    "    return \"r\"\n" \
    "  endif\n" \
    others_ \
    "endfunction\n" \
    "function log_event takes nothing returns nothing\n" \
    "  local integer e = GetHandleId(GetTriggerEventId())\n" \
    "  local string s = \"N\"\n" \
    "  if e == 20 then\n" \
    "    set s = \"dead\" + log_name(GetKillingUnit())\n" \
    "  elseif e < 38 then\n" \
    "    set s = SubString(\"T+TxT-\", e * 2 - 64, e * 2 - 62)\n" \
    "  elseif e <= 40 then\n" \
    "    set s = OrderId2String(GetIssuedOrderId())\n" \
    "    if e == 40 then\n" \
    "      set s = s + \">\" + log_name(GetOrderTargetUnit())\n" \
    "    endif\n" \
    "  elseif e != 279 then\n" \
    "    set s = SubString(\"HCEF\", e - 275, e - 274) + log_name(GetSpellTargetUnit())\n" \
    "  endif\n" \
    "  set seen = seen + log_name(GetTriggerUnit()) + \":\" + s + \" \"\n" \
    "endfunction\n" \
    "function log_enter takes nothing returns boolean\n" \
    "  set seen = seen + log_name(GetFilterUnit()) + \":in \"\n" \
    "  return true\n" \
    "endfunction\n" \
    "function log_hear takes integer first, integer last returns nothing\n" \
    "  local trigger t = CreateTrigger()\n" \
    "  loop\n" \
    "    exitwhen first > last\n" \
    "    call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(first), null)\n" \
    "    set first = first + 1\n" \
    "  endloop\n" \
    "  call TriggerAddAction(t, function log_event)\n" \
    "endfunction\n" \
    "function log_start takes nothing returns nothing\n" \
    "  local region world = CreateRegion()\n" \
    "  call log_hear(20, 20)\n" \
    "  call log_hear(32, 34)\n" \
    "  call log_hear(38, 40)\n" \
    "  call log_hear(275, 279)\n" \
    "  call RegionAddRect(world, Rect(-900.0, -900.0, 900.0, 900.0))\n" \
    "  call TriggerRegisterEnterRegion(CreateTrigger(), world, Filter(function log_enter))\n" \
    "endfunction\n" \
    /* Player 0's next unit of that type that is neither p nor q. */ \
    "function log_pick takes integer id returns unit\n" \
    "  local group g = CreateGroup()\n" \
    "  local unit u\n" \
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n" \
    "  loop\n" \
    "    set u = FirstOfGroup(g)\n" \
    "    exitwhen u == null or (GetUnitTypeId(u) == id and u != p and u != q)\n" \
    "    call GroupRemoveUnit(g, u)\n" \
    "  endloop\n" \
    "  call DestroyGroup(g)\n" \
    "  return u\n" \
    "endfunction\n" \
    /* The log since the last look, and the orders of p and q. */ \
    "function log_saw takes string want, string a, string b returns nothing\n" \
    "  call BJassAssert(seen == want, \"saw \" + seen)\n" \
    "  call BJassAssert(GetUnitCurrentOrder(p) == OrderId(a), \"p reads \" + OrderId2String(GetUnitCurrentOrder(p)))\n" \
    "  call BJassAssert(GetUnitCurrentOrder(q) == OrderId(b), \"q reads \" + OrderId2String(GetUnitCurrentOrder(q)))\n" \
    "  set seen = \"\"\n" \
    "endfunction\n" \
    "function log_now takes unit u, string order returns nothing\n" \
    "  call BJassAssert(IssueImmediateOrder(u, order), order + \" taken\")\n" \
    "endfunction\n" \
    "function log_at takes unit u, string order, unit t returns nothing\n" \
    "  call BJassAssert(IssueTargetOrder(u, order, t), order + \" taken\")\n" \
    "endfunction\n"

/* Runs one of the script's functions; the error of a failed BJassAssert says what it saw. */
static inline void event_log_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "    %s: %s\n", function, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static inline void event_log_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

#endif
#endif
