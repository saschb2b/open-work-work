/*
 * t_event_registered_late.c -- a trigger registered after an event never runs for it (#937). 1.29.2 runs a trigger
 * when its event happens; measured on Lost Temple (ai-heal-beat.j, in the AI workers' notes): in main, Footman F was
 * ordered "stop", then T1 was registered on player 0's issued orders, then F was ordered "holdposition", and T1 ran
 * for "holdposition" only; in a timer, F was ordered "stop" and T2 registered after it, and only T1 ran for it. The
 * engine queues events and runs them at the frame's pass, so a trigger registered in between ran for the earlier
 * ones too.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_event_registered_late, a_trigger_never_runs_for_an_earlier_event) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string rl_log = \"\"\n"
        "  unit rl_f = null\n"
        "endglobals\n"
        "function RL_T1 takes nothing returns nothing\n"
        "  set rl_log = rl_log + \" T1:\" + OrderId2String(GetIssuedOrderId())\n"
        "endfunction\n"
        "function RL_T2 takes nothing returns nothing\n"
        "  set rl_log = rl_log + \" T2:\" + OrderId2String(GetIssuedOrderId())\n"
        "endfunction\n"
        "function RL_Register takes code c returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, c)\n"
        "endfunction\n"
        "function RL_Later takes nothing returns nothing\n"
        "  set rl_log = rl_log + \" |\"\n"
        "  call IssueImmediateOrder(rl_f, \"stop\")\n"
        "  call RL_Register(function RL_T2)\n"
        "endfunction\n"
        "function RL_Last takes nothing returns nothing\n"
        "  set rl_log = rl_log + \" |\"\n"
        "  call IssueImmediateOrder(rl_f, \"holdposition\")\n"
        "endfunction\n"
        "function RL_Verify takes nothing returns nothing\n"
        "  call BJassAssert(rl_log == \" T1:holdposition | T1:stop | T1:holdposition T2:holdposition\", \"a late trigger ran: \" + rl_log)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set rl_f = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call IssueImmediateOrder(rl_f, \"stop\")\n"
        "  call RL_Register(function RL_T1)\n"
        "  call IssueImmediateOrder(rl_f, \"holdposition\")\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    FOR_LOOP(i, 2) {
        jass_callbyname(level.vm, i ? "RL_Last" : "RL_Later", true);
        jass_runevents(level.vm); /* the call itself */
        G_RunEvents();
        jass_runevents(level.vm); /* the triggers' actions */
    }
    jass_callbyname(level.vm, "RL_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* A save made between the order and the frame's pass keeps the registration's ordinal: after loading, the trigger
 * registered after the queued "stop" still does not run for it. The order comes from the game, as a player's or a
 * computer's does: a script's IssueImmediateOrder runs its triggers before it returns (#1274) and leaves none queued. */
TEST(wc3_event_registered_late, the_registration_ordinal_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-event-registered-late-save-test.bin");
    edict_t *foot = NULL;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer rs_runs = 0\n"
        "endglobals\n"
        "function RS_T1 takes nothing returns nothing\n"
        "  set rs_runs = rs_runs + 1\n"
        "endfunction\n"
        "function RS_Verify takes nothing returns nothing\n"
        "  call BJassAssert(rs_runs == 0, \"the late trigger ran after the load: \" + I2S(rs_runs))\n"
        "endfunction\n"
        "function RS_Register takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function RS_T1)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h','f','o','o')) foot = &globals.edicts[i];
    T_ASSERT(foot && G_IssueImmediateOrderById(foot, G_StringOrderId("stop")));
    jass_callbyname(level.vm, "RS_Register", true);
    jass_runevents(level.vm);
    T_ASSERT(level.events.write > level.events.read);
    T_ASSERT(WriteGame(filename));
    FOR_LOOP(i, MAX_EVENTS) level.events.handlers[i].since = 0; /* only the save can bring it back */
    T_ASSERT(ReadGame(filename));
    T_ASSERT(level.events.write > level.events.read);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "RS_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    remove(filename);
}

#endif
