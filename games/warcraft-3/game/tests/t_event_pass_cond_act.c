#ifdef BZ_TESTS
/* 1.29.2's event pass runs each trigger's condition and then its actions before the next trigger's turn (#1315, probe
 * event-pass-order.j): trigger A's action disabled B, and B's condition never ran for that unit. Ours evaluated every
 * condition first and ran the actions afterwards, so B's condition and action ran too. A trigger A's action registers
 * (C) hears only later events, in both. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_event_pass_cond_act, each_trigger_runs_its_actions_before_the_next_condition) {
    player_t *saved_currentplayer = currentplayer;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string epc_log = \"\"\n"
        "  region epc_region = null\n"
        "  trigger epc_b = null\n"
        "  boolean epc_c_made = false\n"
        "endglobals\n"
        "function epc_name takes unit u returns string\n"
        "  if GetUnitTypeId(u) == 'hfoo' then\n"
        "    return \"foot\"\n"
        "  elseif GetUnitTypeId(u) == 'hpea' then\n"
        "    return \"pea\"\n"
        "  endif\n"
        "  return \"kni\"\n"
        "endfunction\n"
        "function epc_log_row takes string what returns boolean\n"
        "  set epc_log = epc_log + what + \" \" + epc_name(GetTriggerUnit()) + \"|\"\n"
        "  return true\n"
        "endfunction\n"
        "function epc_c_cond takes nothing returns boolean\n"
        "  return epc_log_row(\"c-cond\")\n"
        "endfunction\n"
        "function epc_c_act takes nothing returns nothing\n"
        "  call epc_log_row(\"c-act\")\n"
        "endfunction\n"
        "function epc_a_cond takes nothing returns boolean\n"
        "  return epc_log_row(\"a-cond\")\n"
        "endfunction\n"
        "function epc_a_act takes nothing returns nothing\n"
        "  local trigger c\n"
        "  call epc_log_row(\"a-act\")\n"
        "  if not epc_c_made then\n"
        "    set epc_c_made = true\n"
        "    call DisableTrigger(epc_b)\n"
        "    set c = CreateTrigger()\n"
        "    call TriggerRegisterEnterRegion(c, epc_region, null)\n"
        "    call TriggerAddCondition(c, Condition(function epc_c_cond))\n"
        "    call TriggerAddAction(c, function epc_c_act)\n"
        "  endif\n"
        "endfunction\n"
        "function epc_b_cond takes nothing returns boolean\n"
        "  return epc_log_row(\"b-cond\")\n"
        "endfunction\n"
        "function epc_b_act takes nothing returns nothing\n"
        "  call epc_log_row(\"b-act\")\n"
        "endfunction\n"
        "function epc_knight takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'Hpal', 0.0, -100.0, 270.0)\n"
        "endfunction\n"
        "function epc_verify takes nothing returns nothing\n"
        "  local string want = \"a-cond foot|a-act foot|a-cond pea|a-act pea|a-cond kni|a-act kni|c-cond kni|c-act kni|\"\n"
        "  call BJassAssert(epc_log == want, \"[\" + epc_log + \"]\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger a = CreateTrigger()\n"
        "  set epc_region = CreateRegion()\n"
        "  call RegionAddRect(epc_region, Rect(-600.0, -600.0, 600.0, 400.0))\n"
        "  call TriggerRegisterEnterRegion(a, epc_region, null)\n"
        "  call TriggerAddCondition(a, Condition(function epc_a_cond))\n"
        "  call TriggerAddAction(a, function epc_a_act)\n"
        "  set epc_b = CreateTrigger()\n"
        "  call TriggerRegisterEnterRegion(epc_b, epc_region, null)\n"
        "  call TriggerAddCondition(epc_b, Condition(function epc_b_cond))\n"
        "  call TriggerAddAction(epc_b, function epc_b_act)\n"
        "  call CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)\n"
        "  call CreateUnit(Player(0), 'hpea', 100.0, -100.0, 270.0)\n"
        "endfunction\n"));
    G_RunEntities();
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "epc_knight", true);
    jass_runevents(level.vm);
    G_RunEntities();
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "epc_verify", true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) T_STREQ(jass_rterror_message(level.vm), "");
    currentplayer = saved_currentplayer;
}
#endif
