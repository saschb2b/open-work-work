#ifdef BZ_TESTS
/*
 * t_pause_from_event.c - a trigger a player's input starts pauses the game, sleeps and lets it go on (issue #2994).
 * In 1.29.2 the sleeps ran on through PauseGame: four of one second held the game for about 4.4 s and it played on
 * (stage s8 of input-number-pad.j). Ours stayed paused for good. A first sleep waits for one finished run of events,
 * and none ran while the game stood still.
 */
#include "t_utils.h"

static cstring_t const pfe_script =
    "globals\n"
    " timer clock = CreateTimer()\n"
    " integer done = 0\n"
    "endglobals\n"
    "function Pause takes nothing returns nothing\n"
    " local integer i = 0\n"
    " call PauseGame(true)\n"
    " loop\n"
    "  exitwhen i >= 4\n"
    "  call TriggerSleepAction(1.0)\n"
    "  set i = i + 1\n"
    " endloop\n"
    " set done = R2I(TimerGetElapsed(clock)*1000.0+0.5) + 1\n"
    " call PauseGame(false)\n"
    "endfunction\n"
    "function Nested takes nothing returns nothing\n"
    " call ExecuteFunc(\"Pause\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TimerStart(clock, 100.0, false, null)\n"
    " call TriggerRegisterPlayerChatEvent(t, Player(0), \"p\", true)\n"
    " call TriggerAddAction(t, function Pause)\n"
    " set t = CreateTrigger()\n"
    " call TriggerRegisterPlayerChatEvent(t, Player(0), \"n\", true)\n"
    " call TriggerAddAction(t, function Nested)\n"
    "endfunction\n"
    "function Held takes nothing returns nothing\n"
    " call BJassAssert(done == 0, I2S(done))\n"
    "endfunction\n"
    "function Released takes nothing returns nothing\n"
    " call BJassAssert(done == 301, \"the game clock moved: \" + I2S(done))\n"
    "endfunction\n";

/* Escape's trigger ends the pause that a chat line began: 1.29.2 ran it under the pause (input-pause-orders.j). Ours
 * kept the event for the next game frame, which never came. */
static cstring_t const pfe_escape =
    "function Pause takes nothing returns nothing\n"
    " call PauseGame(true)\n"
    "endfunction\n"
    "function Open takes nothing returns nothing\n"
    " call PauseGame(false)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerChatEvent(t, Player(0), \"p\", true)\n"
    " call TriggerAddAction(t, function Pause)\n"
    " set t = CreateTrigger()\n"
    " call TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_END_CINEMATIC)\n"
    " call TriggerAddAction(t, function Open)\n"
    "endfunction\n";

static void pfe_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

static void pfe_check(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "pause from event: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* One script per test: a second one would leave the first's chat triggers behind, whose functions went with its VM. */
static void pfe_sleeps_through(cstring_t line) {
    setup_test_world();
    level.started = level.scriptsStarted = true, level.setup.speed = 2;
    T_ASSERT(run_test_jass(pfe_script));
    pfe_frames(3);
    G_ClientCommand(g_edicts, 2, (cstring_t[]){ "say", line });
    T_ASSERT(level.script_paused);
    FOR_LOOP(k, 42) G_PausedFrame(FRAMETIME);
    T_ASSERT(level.script_paused);
    pfe_check("Held");
    FOR_LOOP(k, 4) G_PausedFrame(FRAMETIME);
    T_ASSERT(!level.script_paused);
    pfe_check("Released");
}

TEST(wc3_pause_from_event, the_sleeping_trigger_ends_its_own_pause) { pfe_sleeps_through("p"); }

TEST(wc3_pause_from_event, so_does_the_function_it_executes) { pfe_sleeps_through("n"); }

TEST(wc3_pause_from_event, escape_ends_a_pause) {
    setup_test_world();
    level.started = level.scriptsStarted = true, level.setup.speed = 2;
    T_ASSERT(run_test_jass(pfe_escape));
    pfe_frames(3);
    G_ClientCommand(g_edicts, 2, (cstring_t[]){ "say", "p" });
    T_ASSERT(level.script_paused);
    G_PausedFrame(FRAMETIME);
    T_ASSERT(level.script_paused);
    G_ClientCommand(g_edicts, 1, (cstring_t[]){ "cancel" });
    G_PausedFrame(FRAMETIME);
    T_ASSERT(!level.script_paused);
}
#endif
