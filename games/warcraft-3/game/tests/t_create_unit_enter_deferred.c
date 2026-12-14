#ifdef BZ_TESTS
/* 1.29.2 evaluates a region-enter filter inside CreateUnit but runs the trigger's condition and actions on the event
 * pass after the script (#1275, probe create-unit-enter.j: make, filter, refuse, made for both units, then cond and act
 * for each). Ours ran condition and actions inside CreateUnit too. The tail is only counted: 1.29.2 runs each
 * condition with its actions, ours every condition first (#1315). */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_create_unit_enter_deferred, filter_runs_inside_create_unit_and_actions_after_the_script) {
    player_t *saved_currentplayer = currentplayer;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string g_log = \"\"\n"
        "endglobals\n"
        "function cued_name takes unit u returns string\n"
        "  if GetUnitTypeId(u) == 'hfoo' then\n"
        "    return \"foot\"\n"
        "  endif\n"
        "  return \"pea\"\n"
        "endfunction\n"
        "function cued_filter takes nothing returns boolean\n"
        "  set g_log = g_log + \"filter \" + cued_name(GetFilterUnit()) + \"|\"\n"
        "  return true\n"
        "endfunction\n"
        "function cued_refuse takes nothing returns boolean\n"
        "  set g_log = g_log + \"refuse \" + cued_name(GetFilterUnit()) + \"|\"\n"
        "  return false\n"
        "endfunction\n"
        "function cued_cond takes nothing returns boolean\n"
        "  set g_log = g_log + \"cond \" + cued_name(GetTriggerUnit()) + \"|\"\n"
        "  return true\n"
        "endfunction\n"
        "function cued_act takes nothing returns nothing\n"
        "  set g_log = g_log + \"act \" + cued_name(GetTriggerUnit()) + \"|\"\n"
        "endfunction\n"
        "function cued_verify takes nothing returns nothing\n"
        "  local string head = \"make foot|filter foot|refuse foot|made foot|make pea|filter pea|refuse pea|made pea|\"\n"
        "  local integer n = StringLength(head)\n"
        "  call BJassAssert(SubString(g_log, 0, n) == head, \"[\" + g_log + \"]\")\n"
        "  call BJassAssert(StringLength(g_log) == n + StringLength(\"cond foot|act foot|cond pea|act pea|\"), \"[\" + g_log + \"]\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local region r = CreateRegion()\n"
        "  local trigger t = CreateTrigger()\n"
        "  local trigger x = CreateTrigger()\n"
        "  call RegionAddRect(r, Rect(-512.0, -512.0, 512.0, 512.0))\n"
        "  call TriggerRegisterEnterRegion(t, r, Filter(function cued_filter))\n"
        "  call TriggerAddCondition(t, Condition(function cued_cond))\n"
        "  call TriggerAddAction(t, function cued_act)\n"
        "  call TriggerRegisterEnterRegion(x, r, Filter(function cued_refuse))\n"
        "  call TriggerAddAction(x, function cued_act)\n"
        "  set g_log = g_log + \"make foot|\"\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set g_log = g_log + \"made foot|make pea|\"\n"
        "  call CreateUnit(Player(0), 'hpea', 128.0, 0.0, 0.0)\n"
        "  set g_log = g_log + \"made pea|\"\n"
        "endfunction\n"));
    G_RunEntities();
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "cued_verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    currentplayer = saved_currentplayer;
}
#endif
