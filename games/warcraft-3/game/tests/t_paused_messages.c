#ifdef BZ_TESTS
/*
 * t_paused_messages.c — a paused game's text messages time out on real time, as 1.29.2's do (#809). Measured
 * 2026-12-13: under PauseGame (Footman Frenzy's victory dialog), a script dialog's pause and the F10 menu's (probe
 * pz1: a 25 s message is gone after 30 s in the menu), the message timed out while the game clock stood still.
 * The server calls PausedFrame every FRAMETIME of a pause (server_paused_frame.*); this drives the game's side.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_paused_messages, messages_time_out_on_real_time_while_paused) {
    gameClient_t *gc = &game.clients[0];
    uint32_t start;

    setup_test_world();
    memset(&gc->message, 0, sizeof(gc->message));
    level.time = 100;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 0.0, \"Permanent\")\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 5.0, \"Five seconds\")\n"
        "endfunction\n"));
    T_STREQ(gc->message.lines[0].text, "Five seconds");
    start = level.time;

    globals.PausedFrame(4000);
    T_EQ(level.time, start);
    T_EQ(gc->message.lines[0].alpha, 255);
    globals.PausedFrame(2500); /* 1.5 s into the 3 s fade */
    T_EQ(gc->message.lines[0].alpha, 127);
    globals.PausedFrame(2000);
    T_EQ(gc->message.lines[0].alpha, 0);
    T_STREQ(gc->message.lines[1].text, "Permanent");
    T_EQ(gc->message.lines[1].alpha, 255);
    T_EQ(level.time, start);
    memset(&gc->message, 0, sizeof(gc->message));
}

#endif
