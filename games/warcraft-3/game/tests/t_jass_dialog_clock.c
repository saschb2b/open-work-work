#ifdef BZ_TESTS
#include "t_utils.h"

static void jdc_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void jdc_unicast(edict_t *ent) { (void)ent; }
static bool jdc_paused;
static void jdc_pause(bool on) { jdc_paused = on; }

/* Three deadlines cross the opening. The first request comes due last. The opening turn runs in
 * deadline order, then the answer releases the parents in reverse request order. */
static char const jdc_map[] =
    "globals\n"
    " dialog dlg = DialogCreate()\n"
    " integer pulses = 0\n"
    " integer picked = 0\n"
    " integer seq = 0\n"
    " integer kept = 0\n"
    "endglobals\n"
    "function Pulse takes nothing returns nothing\n"
    " set pulses = pulses + 1\n"
    "endfunction\n"
    "function Pick takes nothing returns nothing\n"
    " set picked = pulses\n"
    " set seq = seq*10 + 3\n"
    "endfunction\n"
    "function Long takes nothing returns nothing\n"
    " call TriggerSleepAction(2.0)\n"
    " set kept = kept + 1\n"
    "endfunction\n"
    "function Old takes nothing returns nothing\n"
    " call TriggerSleepAction(0.31)\n"
    " call Long()\n"
    "endfunction\n"
    "function First takes nothing returns nothing\n"
    " call TriggerSleepAction(0.395)\n"
    " set seq = seq*10 + 6\n"
    " call TriggerSleepAction(2.0)\n"
    " set seq = seq*10 + 7\n"
    "endfunction\n"
    "function Peer takes nothing returns nothing\n"
    " call TriggerSleepAction(0.38)\n"
    " set seq = seq*10 + 1\n"
    " call ExecuteFunc(\"Long\")\n"
    " call TriggerSleepAction(2.0)\n"
    " set seq = seq*10 + 5\n"
    "endfunction\n"
    "function Later takes nothing returns nothing\n"
    " call TriggerSleepAction(0.05)\n"
    " set seq = seq*10 + 2\n"
    " call ExecuteFunc(\"Long\")\n"
    " call TriggerSleepAction(2.0)\n"
    " set seq = seq*10 + 4\n"
    "endfunction\n"
    "function Show takes nothing returns nothing\n"
    " call DialogDisplay(Player(0),dlg,true)\n"
    " call ExecuteFunc(\"Later\")\n"
    "endfunction\n"
    "function Hide takes nothing returns nothing\n"
    " call DialogDisplay(Player(0),dlg,false)\n"
    "endfunction\n"
    "function Cancel takes nothing returns nothing\n"
    " call TimerStart(CreateTimer(),0.36,false,function Hide)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call DialogAddButton(dlg,\"Vote\",78)\n"
    " call TriggerRegisterDialogEvent(t,dlg)\n"
    " call TriggerAddAction(t,function Pick)\n"
    " call TimerStart(CreateTimer(),0.025,true,function Pulse)\n"
    " call ExecuteFunc(\"Old\")\n"
    " call ExecuteFunc(\"First\")\n"
    " call ExecuteFunc(\"Peer\")\n"
    " call TimerStart(CreateTimer(),0.337,false,function Show)\n"
    "endfunction\n"
    "function Held takes nothing returns nothing\n"
    " call BJassAssert(seq == 126 and picked == 0 and kept == 0, I2S(seq))\n"
    "endfunction\n"
    "function Frozen takes nothing returns nothing\n"
    " call BJassAssert(pulses == 16, I2S(pulses))\n"
    "endfunction\n"
    "function Early takes nothing returns nothing\n"
    " call BJassAssert(seq == 1263457 and kept == 0, I2S(seq) + I2S(kept))\n"
    " call BJassAssert(picked == 16, I2S(picked))\n"
    "endfunction\n"
    "function Answer takes nothing returns nothing\n"
    " call BJassAssert(seq == 1263 and picked == 16, I2S(seq) + I2S(picked))\n"
    "endfunction\n"
    "function Late takes nothing returns nothing\n"
    " call BJassAssert(seq == 1263457 and kept == 3, I2S(kept))\n"
    "endfunction\n";

static void jdc_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

static void jdc_check(cstring_t name) {
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "dialog: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void jdc_begin(void) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.setup.speed = 2;
    gi.Write = jdc_write;
    gi.unicast = jdc_unicast;
    gi.SetPaused = jdc_pause;
    G_SetClientConnected(g_edicts, true);
}

/* Drive the server's pause gate. A long hold cannot pay even part of a fresh child's delay. */
static void jdc_run(uint32_t hold) {
    struct game_import saved = gi;
    jdc_begin();
    T_ASSERT(run_test_jass(jdc_map));
    FOR_LOOP(i, 4) jdc_frame();
    T_ASSERT(jdc_paused);
    globals.PausedFrame(hold);
    jdc_check("Held");
    jdc_check("Frozen");
    G_JassDialogClick(g_edicts, level.dialogs[0].id, level.dialog_buttons[0].id);
    T_ASSERT(!jdc_paused);
    jdc_frame();
    jdc_check("Answer");
    FOR_LOOP(i, 2) jdc_frame();
    jdc_check("Early");
    FOR_LOOP(i, 16) jdc_frame();
    jdc_check("Early");
    FOR_LOOP(i, 2) jdc_frame();
    jdc_check("Late");
    G_SetClientConnected(g_edicts, false);
    gi = saved;
}

TEST(wc3_jass_dialog_clock, short_hold) { jdc_run(500); }
TEST(wc3_jass_dialog_clock, long_hold) { jdc_run(6000); }

/* Neither closing it before the turn nor another player observing it creates a pause boundary. */
static void jdc_unpaused(bool cancel) {
    struct game_import saved = gi;
    jdc_begin();
    if (!cancel) G_SetClientConnected(g_edicts + 1, true);
    T_ASSERT(run_test_jass(jdc_map));
    if (cancel) jdc_check("Cancel");
    FOR_LOOP(i, 8) jdc_frame();
    T_ASSERT(!jdc_paused);
    jdc_check("Held");
    if (!cancel) G_SetClientConnected(g_edicts + 1, false);
    G_SetClientConnected(g_edicts, false);
    gi = saved;
}

TEST(wc3_jass_dialog_clock, hidden_while_opening) { jdc_unpaused(true); }
TEST(wc3_jass_dialog_clock, two_clients_keep_running) { jdc_unpaused(false); }

/* With no sleepers due, the partial turn after a timer opens the next dialog did not stop the clock.
 * Both retail runs answered at 5.1499 with 51 income ticks, after the first answer at 0.425. */
static void jdc_timer(bool fresh) {
    struct game_import saved = gi;
    jdc_begin();
    T_ASSERT(run_test_jass(
        "globals\n"
        " dialog dlg = DialogCreate()\n"
        " timer clock = CreateTimer()\n"
        " integer ticks = 0\n"
        " integer answers = 0\n"
        " integer stage = 0\n"
        "endglobals\n"
        "function Tick takes nothing returns nothing\n"
        " set ticks = ticks + 1\n"
        "endfunction\n"
        "function EnableWatch takes nothing returns nothing\n"
        " set stage = 1\n"
        "endfunction\n"
        "function Watch takes nothing returns nothing\n"
        " call TriggerSleepAction(0.0)\n"
        " call BJassAssert(answers == 1 and ticks >= 51, I2S(ticks))\n"
        " set stage = 2\n"
        " call TriggerSleepAction(2.0)\n"
        " call BJassAssert(answers == 2, I2S(answers))\n"
        " set stage = 3\n"
        "endfunction\n"
        "function Show takes nothing returns nothing\n"
        " call DialogDisplay(Player(0),dlg,true)\n"
        " if stage == 1 then\n"
        "  call ExecuteFunc(\"Watch\")\n"
        " endif\n"
        "endfunction\n"
        "function Pick takes nothing returns nothing\n"
        " set answers = answers + 1\n"
        " if answers == 1 then\n"
        "  call BJassAssert(ticks == 4 and TimerGetElapsed(clock) == 0.425, I2S(ticks))\n"
        " elseif stage == 0 then\n"
        "  call BJassAssert(ticks == 51 and TimerGetElapsed(clock) == 5.15, I2S(ticks))\n"
        " else\n"
        "  call BJassAssert(stage == 2 and ticks >= 51, I2S(ticks))\n"
        " endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " call DialogAddButton(dlg,\"Vote\",78)\n"
        " call TriggerRegisterDialogEvent(t,dlg)\n"
        " call TriggerAddAction(t,function Pick)\n"
        " call TimerStart(clock,100.0,false,null)\n"
        " call TimerStart(CreateTimer(),0.1,true,function Tick)\n"
        " call TimerStart(CreateTimer(),0.3,false,function Show)\n"
        " call TimerStart(CreateTimer(),5.0,false,function Show)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        " call BJassAssert(answers == 2, I2S(answers))\n"
        "endfunction\n"
        "function CheckWake takes nothing returns nothing\n"
        " call BJassAssert(stage == 3, I2S(stage))\n"
        "endfunction\n"));
    FOR_LOOP(i, 4) jdc_frame();
    T_ASSERT(jdc_paused);
    G_JassDialogClick(g_edicts, level.dialogs[0].id, level.dialog_buttons[0].id);
    if (fresh) jdc_check("EnableWatch");
    FOR_LOOP(i, 47) jdc_frame();
    T_ASSERT(!jdc_paused);
    if (!jdc_paused) jdc_frame();
    T_ASSERT(jdc_paused);
    G_JassDialogClick(g_edicts, level.dialogs[0].id, level.dialog_buttons[0].id);
    jdc_frame();
    jdc_check("Check");
    if (fresh) {
        FOR_LOOP(i, 3) jdc_frame();
        jdc_check("CheckWake");
    }
    G_SetClientConnected(g_edicts, false);
    gi = saved;
}

TEST(wc3_jass_dialog_clock, idle_timer_opening_finishes_a_turn) { jdc_timer(false); }
TEST(wc3_jass_dialog_clock, new_zero_wait_cannot_accept_a_partial_turn) { jdc_timer(true); }

/* The resumed caller's next 0.1 s wait and an independent timer run before the dialog stops play. */
TEST(wc3_jass_dialog_clock, opening_from_a_wait_gets_the_next_turn) {
    struct game_import saved = gi;
    jdc_begin();
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer count = 0\n"
        " timer clock = CreateTimer()\n"
        " dialog dlg = DialogCreate()\n"
        "endglobals\n"
        "function Tick takes nothing returns nothing\n"
        " set count = count + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(clock,10.0,false,null)\n"
        " call DialogAddButton(dlg,\"Vote\",78)\n"
        " call TriggerSleepAction(0.1)\n"
        " call TriggerSleepAction(0.1)\n"
        " call DialogDisplay(Player(0),dlg,true)\n"
        " call TimerStart(CreateTimer(),0.05,false,function Tick)\n"
        " call TriggerSleepAction(0.1)\n"
        " set count = count + 10\n"
        " call TriggerSleepAction(6.0)\n"
        " set count = count + 100\n"
        " call BJassAssert(TimerGetElapsed(clock) == 0.525, R2S(TimerGetElapsed(clock)))\n"
        "endfunction\n"
        "function Held takes nothing returns nothing\n"
        " call BJassAssert(count == 11, I2S(count))\n"
        "endfunction\n"
        "function Early takes nothing returns nothing\n"
        " call BJassAssert(count == 111, I2S(count))\n"
        "endfunction\n"));
    FOR_LOOP(i, 3) jdc_frame();
    T_ASSERT(!jdc_paused);
    if (!jdc_paused) jdc_frame();
    T_ASSERT(jdc_paused);
    globals.PausedFrame(500);
    jdc_check("Held");
    G_JassDialogClick(g_edicts, level.dialogs[0].id, level.dialog_buttons[0].id);
    T_ASSERT(!jdc_paused);
    FOR_LOOP(i, 3) jdc_frame();
    jdc_check("Early");
    G_SetClientConnected(g_edicts, false);
    gi = saved;
}
#endif
