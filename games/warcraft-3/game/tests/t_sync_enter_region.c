#ifdef BZ_TESTS
/* Retail Warcraft III evaluates TriggerRegisterEnterRegion filters synchronously inside CreateUnit so
 * UnitIndexer-style scripts can read GetUnitUserData(u) immediately on the line after CreateUnit. The trigger's
 * actions run on the event pass after the script (#1275, probe create-unit-enter.j). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_sync_enter_region, create_unit_runs_enter_region_filter_synchronously) {
    player_t *saved_currentplayer = currentplayer;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer g_next_id = 0\n"
        "  integer g_action_count = 0\n"
        "  unit g_last_entered = null\n"
        "endglobals\n"
        "function on_index_filter takes nothing returns boolean\n"
        "  local unit u = GetFilterUnit()\n"
        "  if GetUnitUserData(u) == 0 then\n"
        "    set g_next_id = g_next_id + 1\n"
        "    call SetUnitUserData(u, g_next_id)\n"
        "  endif\n"
        "  return false\n"
        "endfunction\n"
        "function on_enter_action takes nothing returns nothing\n"
        "  set g_action_count = g_action_count + 1\n"
        "  set g_last_entered = GetEnteringUnit()\n"
        "endfunction\n"
        "function verify_no_double_fire takes nothing returns nothing\n"
        "  call BJassAssert(g_next_id == 2, \"expected 2 indexed units\")\n"
        "  call BJassAssert(g_action_count == 2 and g_last_entered != null, \"expected 2 enter actions, no double fire\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local region r = CreateRegion()\n"
        "  local trigger idx = CreateTrigger()\n"
        "  local trigger act = CreateTrigger()\n"
        "  local unit u1\n"
        "  local unit u2\n"
        "  call RegionAddRect(r, Rect(-512.0, -512.0, 512.0, 512.0))\n"
        "  call TriggerRegisterEnterRegion(idx, r, Filter(function on_index_filter))\n"
        "  call TriggerRegisterEnterRegion(act, r, null)\n"
        "  call TriggerAddAction(act, function on_enter_action)\n"
        "  set u1 = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetUnitUserData(u1) == 1, \"u1 must be indexed before CreateUnit returns\")\n"
        "  call BJassAssert(g_action_count == 0, \"enter action must wait for the event pass\")\n"
        "  set u2 = CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetUnitUserData(u2) == 2, \"u2 must be indexed before CreateUnit returns\")\n"
        "  call BJassAssert(g_action_count == 0, \"u2 enter action must wait for the event pass\")\n"
        "endfunction\n"));
    G_RunEntities();
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "verify_no_double_fire", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    currentplayer = saved_currentplayer;
}
#endif
