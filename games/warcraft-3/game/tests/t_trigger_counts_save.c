#ifdef BZ_TESTS
#include "t_utils.h"

/* Creating or executing everything in main can hide lost state when the script initializes on load (#2671). */
TEST(wc3_save, loaded_event_sees_runtime_trigger_counts_and_retired_handles) {
    reset_entities();
    setup_test_world();
    static char const script[] =
        "globals\n"
        "  trigger a = null\n  trigger b = null\n  trigger c = null\n"
        "  integer hits = 0\n  integer aid = 0\n  integer bid = 0\n  integer cid = 0\n"
        "endglobals\n"
        "function Hit takes nothing returns nothing\n"
        "  set hits = hits + 1\n"
        "endfunction\n"
        "function Counts takes trigger t returns string\n"
        "  return I2S(GetTriggerEvalCount(t)) + \"/\" + I2S(GetTriggerExecCount(t))\n"
        "endfunction\n"
        "function Loaded takes nothing returns nothing\n"
        "  call BJassAssert(GetHandleId(a) == aid and GetHandleId(b) == bid and GetHandleId(c) == cid, \"ids\")\n"
        "  call BJassAssert(IsTriggerEnabled(a) and not IsTriggerEnabled(b) and not IsTriggerEnabled(c), \"enabled\")\n"
        "  call SetPlayerName(Player(0), Counts(a) + \",\" + Counts(b) + \",\" + Counts(c))\n"
        "  call TriggerExecute(a)\n"
        "  call BJassAssert(hits == 4, \"enabled action\")\n"
        "  call TriggerExecute(b)\n"
        "  call BJassAssert(hits == 5, \"disabled action\")\n"
        "  call TriggerExecute(c)\n"
        "  call SetPlayerName(Player(1), I2S(hits) + \":\" + Counts(a) + \",\" + Counts(b) + \",\" + Counts(c))\n"
        "endfunction\n"
        "function Runtime takes nothing returns nothing\n"
        "  set b = CreateTrigger()\n  set c = CreateTrigger()\n"
        "  set aid = GetHandleId(a)\n  set bid = GetHandleId(b)\n  set cid = GetHandleId(c)\n"
        "  call TriggerAddAction(b, function Hit)\n  call TriggerAddAction(c, function Hit)\n"
        "  call TriggerExecute(a)\n  call TriggerExecute(a)\n"
        "  call DisableTrigger(b)\n  call TriggerExecute(b)\n  call DestroyTrigger(c)\n"
        "  call BJassAssert(hits == 3 and Counts(a) == \"2/2\" and Counts(b) == \"1/1\", \"before save\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterGameEvent(t, EVENT_GAME_LOADED)\n"
        "  call TriggerAddAction(t, function Loaded)\n"
        "  set a = CreateTrigger()\n  call TriggerAddAction(a, function Hit)\n"
        "endfunction\n";
    T_ASSERT(run_test_jass(script));
    level.time = 300;
    jass_callbyname(level.vm, "Runtime", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    cstring_t file = Test_TempPath("trigger-counts.bin");
    T_ASSERT(WriteGame(file));
    /* A real reload rebuilds main's slots first. An in-place read inherits omitted fields from live memory. */
    G_ClearSaveRegistries();
    reset_test_state();
    setup_test_world();
    T_ASSERT(run_test_jass(script));
    T_ASSERT(ReadGame(file));
    remove(file);
    T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_SCRIPT_RESTORED, "checkpoint.w3z"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(level.triggers[3].destroyed);
    T_EQ(level.triggers[3].destroyed_at, 300u);
    T_STREQ(game.clients[0].ps.name, "2/2,1/1,0/0");
    T_STREQ(game.clients[1].ps.name, "5:3/3,2/2,0/0");
}
#endif
