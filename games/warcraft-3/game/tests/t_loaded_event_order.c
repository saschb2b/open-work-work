#ifdef BZ_TESTS
#include "t_utils.h"

/* A map's initial placements already queued events when it registered the load action (#2541). */
TEST(wc3_save, loaded_event_follows_earlier_registrations) {
    cstring_t file = Test_TempPath("loaded-order.bin");
    reset_entities();
    setup_test_world();
    T_NOT_NULL(G_PublishEvent(NULL, EVENT_GAME_SAVE));
    T_ASSERT(run_test_jass(
        "function restored takes nothing returns nothing\n"
        "  call SetPlayerName(Player(1), \"loaded\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterGameEvent(t, EVENT_GAME_LOADED)\n"
        "  call TriggerAddAction(t, function restored)\n"
        "endfunction\n"));
    G_RunEvents();
    T_ASSERT(level.events.read > 0);
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    remove(file);
    T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_SCRIPT_RESTORED, "checkpoint.w3z"));
    T_STREQ(game.clients[1].ps.name, "loaded");
}
#endif
