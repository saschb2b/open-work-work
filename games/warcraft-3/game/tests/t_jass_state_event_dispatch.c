#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_state_event_dispatch, script_writes_run_before_return_and_survive_reload) {
    cstring_t const path = Test_TempPath("wc3-state-event-dispatch.bin");
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer count = 0\n"
        "  integer last = 0\n"
        "endglobals\n"
        "function changed takes nothing returns nothing\n"
        "  call BJassAssert(GetTriggerPlayer() == Player(0), \"event player\")\n"
        "  set count = count + 1\n"
        "  set last = GetPlayerState(GetTriggerPlayer(), PLAYER_STATE_RESOURCE_GOLD)\n"
        "endfunction\n"
        "function check_after_yield takes nothing returns nothing\n"
        "  call BJassAssert(count == 3 and last == 700, \"no duplicate after yield or load\")\n"
        "endfunction\n"
        "function check_engine takes nothing returns nothing\n"
        "  call BJassAssert(count == 4 and last == 800, \"the frame still reports an engine crossing\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 0)\n"
        "  call TriggerRegisterPlayerStateEvent(t, p, PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 500.0)\n"
        "  call TriggerAddAction(t, function changed)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 450)\n"
        "  call BJassAssert(count == 0, \"450 is below the limit\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 500)\n"
        "  call BJassAssert(count == 1 and last == 500, \"500 fires before the setter returns\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 600)\n"
        "  call BJassAssert(count == 2 and last == 600, \"600 fires while the limit still holds\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 600)\n"
        "  call BJassAssert(count == 2, \"writing the same value does not fire\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 100)\n"
        "  call BJassAssert(count == 2, \"100 is below the limit\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 700)\n"
        "  call BJassAssert(count == 3 and last == 700, \"700 fires before the setter returns\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_after_yield", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_after_yield", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));

    player_t *p = G_GetPlayerByNumber(0);
    G_AddResource(p, PLAYERSTATE_RESOURCE_GOLD, -600);
    G_CheckPlayerStateEvents();
    G_AddResource(p, PLAYERSTATE_RESOURCE_GOLD, 700);
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_engine", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_state_event_dispatch, latest_registration_runs_first_and_nested_writes_finish_immediately) {
    cstring_t const path = Test_TempPath("wc3-state-event-order.bin");
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer order = 0\n"
        "endglobals\n"
        "function first takes nothing returns nothing\n"
        "  set order = order * 10 + 1\n"
        "  if GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == 500 then\n"
        "    call BJassAssert(order == 21, \"second registration ran first\")\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 550)\n"
        "    call BJassAssert(order == 2121, \"nested setter completed before the outer action resumed\")\n"
        "  endif\n"
        "endfunction\n"
        "function second takes nothing returns nothing\n"
        "  set order = order * 10 + 2\n"
        "endfunction\n"
        "function run_nested takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  set order = 0\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 100)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 500)\n"
        "  call BJassAssert(order == 2121, \"outer script resumed after all four callbacks\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local trigger retired = CreateTrigger()\n"
        "  local trigger a = CreateTrigger()\n"
        "  local trigger b = CreateTrigger()\n"
        "  call TriggerRegisterPlayerStateEvent(retired, p, PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 500.0)\n"
        "  call TriggerRegisterPlayerStateEvent(a, p, PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 500.0)\n"
        "  call DestroyTrigger(retired)\n"
        "  call TriggerRegisterPlayerStateEvent(b, p, PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 500.0)\n"
        "  call TriggerAddAction(a, function first)\n"
        "  call TriggerAddAction(b, function second)\n"
        "  call run_nested()\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    T_ASSERT(level.events.handlers[0].handle_generation > 0);
    T_ASSERT(level.events.handlers[0].limit_order > level.events.handlers[1].limit_order);
    T_ASSERT(WriteGame(path));
    level.events.handlers[0].limit_order = 0;
    level.events.handlers[1].limit_order = 0;
    level.events.last_limit_order = 0;
    T_ASSERT(ReadGame(path));
    remove(path);
    T_EQ(level.events.last_limit_order, level.events.handlers[0].limit_order);
    jass_callbyname(level.vm, "run_nested", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_state_event_dispatch, computed_and_written_upkeep_fire_in_script_tax_units) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer count = 0\n"
        "  integer tax = 0\n"
        "endglobals\n"
        "function changed takes nothing returns nothing\n"
        "  set count = count + 1\n"
        "  set tax = GetPlayerState(GetTriggerPlayer(), ConvertPlayerState(13))\n"
        "endfunction\n"
        "function check_tax takes nothing returns nothing\n"
        "  call BJassAssert(count == 2 and tax == 47, \"the frame does not repeat either tax event\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 0)\n"
        "  call TriggerRegisterPlayerStateEvent(t, p, ConvertPlayerState(13), GREATER_THAN_OR_EQUAL, 30.0)\n"
        "  call TriggerAddAction(t, function changed)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 51)\n"
        "  call BJassAssert(count == 1 and tax == 30, \"computed upkeep fires with the tax\")\n"
        "  call SetPlayerState(p, ConvertPlayerState(13), 47)\n"
        "  call BJassAssert(count == 2 and tax == 47, \"manual upkeep fires with the tax\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    T_FEQ(level.events.handlers[0].limit_seen, 53.0f, 0.001f);
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_tax", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_state_event_dispatch, variable_events_watch_reals_and_run_inside_assignment) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  real probe_plain = 0.0\n"
        "  real udg_Probe = 0.0\n"
        "  integer probe_integer = 0\n"
        "  integer udg_ProbeInteger = 0\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function changed takes nothing returns nothing\n"
        "  set count = count + 1\n"
        "endfunction\n"
        "function register takes string name returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterVariableEvent(t, name, GREATER_THAN, 5.0)\n"
        "  call TriggerAddAction(t, function changed)\n"
        "endfunction\n"
        "function verify_count takes nothing returns nothing\n"
        "  call BJassAssert(count == 3, \"no deferred variable events\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call register(\"probe_plain\")\n"
        "  call register(\"udg_Probe\")\n"
        "  call register(\"probe_integer\")\n"
        "  call register(\"udg_ProbeInteger\")\n"
        "  set probe_plain = 3.0\n"
        "  set udg_Probe = 3.0\n"
        "  set probe_integer = 3\n"
        "  set udg_ProbeInteger = 3\n"
        "  call BJassAssert(count == 0, \"values below the limit do not fire\")\n"
        "  set probe_plain = 9.0\n"
        "  call BJassAssert(count == 1, \"plain real global fires synchronously\")\n"
        "  set probe_plain = 9.0\n"
        "  call BJassAssert(count == 1, \"repeating the real value does not fire\")\n"
        "  set udg_Probe = 9.0\n"
        "  call BJassAssert(count == 2, \"udg real global fires synchronously\")\n"
        "  set probe_integer = 9\n"
        "  set udg_ProbeInteger = 9\n"
        "  call BJassAssert(count == 2, \"integer globals are not observed\")\n"
        "  set probe_plain = 11.0\n"
        "  call BJassAssert(count == 3, \"another qualifying real write fires\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    G_RunEvents();
    jass_callbyname(level.vm, "verify_count", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
