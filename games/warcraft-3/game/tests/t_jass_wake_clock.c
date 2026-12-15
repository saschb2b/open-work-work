#ifdef BZ_TESTS
#include "t_utils.h"

/* A map's one-shot clock and observations advance only when the server runs a game frame. */
static void jw_begin(uint32_t speed) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.setup.speed = speed;
}

static void jw_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static void jw_check(cstring_t name) {
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "wake: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Lost Temple 1.29.2: successive one-second requests take 1.10, 0.88 and 0.66 game seconds.
 * The independent countdown still fires at exactly 1.000 at every speed. */
static void jw_speed(uint32_t speed, uint32_t expected) {
    char script[1536];
    jw_begin(speed);
    snprintf(script, sizeof(script),
        "globals\n"
        " timer clock = CreateTimer()\n"
        " integer count = 0\n"
        " integer marker = 0\n"
        "endglobals\n"
        "function Marker takes nothing returns nothing\n"
        " set marker = R2I(TimerGetElapsed(clock)*1000.0 + 0.5)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local real at\n"
        " call TimerStart(clock, 100.0, false, null)\n"
        " call TimerStart(CreateTimer(), 1.0, false, function Marker)\n"
        " call TriggerSleepAction(0.0)\n"
        " loop\n"
        "  exitwhen count == 4\n"
        "  set at = TimerGetElapsed(clock)\n"
        "  call TriggerSleepAction(1.0)\n"
        "  call BJassAssert(R2I((TimerGetElapsed(clock)-at)*1000.0+0.5) == %u, R2S(TimerGetElapsed(clock)-at))\n"
        "  set count = count + 1\n"
        " endloop\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(count == 4 and marker == 1000, I2S(count) + I2S(marker))\n"
        "endfunction\n", expected);
    T_ASSERT(run_test_jass(script));
    jw_frames(46);
    jw_check("Verify");
}

TEST(wc3_jass_wake_clock, slow) { jw_speed(0, 660); }
TEST(wc3_jass_wake_clock, normal) { jw_speed(1, 880); }
TEST(wc3_jass_wake_clock, fast) { jw_speed(2, 1100); }

/* A change at 400 ms leaves half a second on the old wait. A wait started in that same callback
 * gets the new pace exactly once. Counters run for 300 and 600 game ms respectively at Slow. */
TEST(wc3_jass_wake_clock, change_speed_with_old_and_new_waits) {
    jw_begin(2);
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer count = 0\n"
        "endglobals\n"
        "function Change takes nothing returns nothing\n"
        " call SetGameSpeed(ConvertGameSpeed(0))\n"
        " call TriggerSleepAction(1.0)\n"
        " set count = count + 10\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(CreateTimer(),0.4,false,function Change)\n"
        " call TriggerSleepAction(0.9)\n"
        " set count = count + 1\n"
        "endfunction\n"
        "function Half takes nothing returns nothing\n"
        " call BJassAssert(count == 1, I2S(count))\n"
        "endfunction\n"
        "function Both takes nothing returns nothing\n"
        " call BJassAssert(count == 11, I2S(count))\n"
        "endfunction\n"));
    jw_frames(9);
    jw_check("Half");
    jw_frames(2);
    jw_check("Both");
}

/* Round-trip the VM in memory with both kinds of suspension live. */
typedef struct {
    unsigned char bytes[16384];
    uint32_t pos;
    bool read;
} jwBuffer_t;

static bool jw_io(void *context, void *data, uint32_t size) {
    jwBuffer_t *buf = context;
    if (size > sizeof(buf->bytes) - buf->pos) return false;
    if (buf->read) memcpy(data, buf->bytes + buf->pos, size);
    else memcpy(buf->bytes + buf->pos, data, size);
    buf->pos += size;
    return true;
}

TEST(wc3_jass_wake_clock, reload_keeps_sound_wait_on_game_clock) {
    jwBuffer_t buf = {0};
    jassSnapshot_t snapshot = { &buf, jw_io };
    jw_begin(2);
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer count = 0\n"
        "endglobals\n"
        "function SoundWait takes nothing returns nothing\n"
        " call TriggerWaitForSound(null,-0.5)\n"
        " set count = count + 10\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call ExecuteFunc(\"SoundWait\")\n"
        " call TriggerSleepAction(0.5)\n"
        " set count = count + 1\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        " call BJassAssert(count == 1, I2S(count))\n"
        "endfunction\n"
        "function Done takes nothing returns nothing\n"
        " call BJassAssert(count == 11, I2S(count))\n"
        "endfunction\n"));
    jw_frames(2);
    T_ASSERT(jass_writesnapshot(level.vm, &snapshot));
    buf.read = true;
    buf.pos = 0;
    T_ASSERT(jass_readsnapshot(level.vm, &snapshot));
    G_SetScriptPaused(true);
    globals.PausedFrame(300);
    jw_check("Check");
    G_SetScriptPaused(false);
    jw_frames(3);
    jw_check("Done");
}

/* Two unrelated waits and the timer finish on one turn. The shorter deadline must go first even
 * when registered last. The periodic clock in retail was still one pulse short at the wake. */
TEST(wc3_jass_wake_clock, deadline_order_precedes_tied_timer) {
    jw_begin(2);
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer order = 0\n"
        "endglobals\n"
        "function Marker takes nothing returns nothing\n"
        " set order = order*10 + 3\n"
        "endfunction\n"
        "function Earlier takes nothing returns nothing\n"
        " call TriggerSleepAction(0.425)\n"
        " set order = order*10 + 1\n"
        "endfunction\n"
        "function Later takes nothing returns nothing\n"
        " call TriggerSleepAction(0.475)\n"
        " set order = order*10 + 2\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(CreateTimer(),0.5,false,function Marker)\n"
        " call ExecuteFunc(\"Later\")\n"
        " call ExecuteFunc(\"Earlier\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(order == 123, I2S(order))\n"
        "endfunction\n"));
    jw_frames(5);
    jw_check("Verify");
}

/* During a pause at map start the game clock is still zero. Subtracting elapsed time first would
 * clamp both deadlines to zero and accidentally use registration order. */
TEST(wc3_jass_wake_clock, paused_before_first_frame) {
    jw_begin(2);
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer order = 0\n"
        "endglobals\n"
        "function Later takes nothing returns nothing\n"
        " call TriggerSleepAction(0.08)\n"
        " set order = order*10 + 2\n"
        " call PauseGame(false)\n"
        "endfunction\n"
        "function Earlier takes nothing returns nothing\n"
        " call TriggerSleepAction(0.04)\n"
        " set order = order*10 + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call PauseGame(true)\n"
        " call ExecuteFunc(\"Later\")\n"
        " call ExecuteFunc(\"Earlier\")\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        " call BJassAssert(order == 12, I2S(order))\n"
        "endfunction\n"));
    T_ASSERT(level.script_paused);
    globals.PausedFrame(100);
    T_ASSERT(!level.script_paused);
    jw_check("Check");
}

/* Enter the pause with a 400 ms old sleeper and two brand new waits. Only the script clock keeps
 * running. A second wait begun inside PausedFrame must not inherit the delta that woke its caller. */
static char const jw_pause[] =
    "globals\n"
    " timer clock = CreateTimer()\n"
    " integer order = 0\n"
    " integer ticks = 0\n"
    "endglobals\n"
    "function Tick takes nothing returns nothing\n"
    " set ticks = ticks + 1\n"
    "endfunction\n"
    "function Fresh takes nothing returns nothing\n"
    " call TriggerSleepAction(0.7)\n"
    " set order = order*10 + 2\n"
    "endfunction\n"
    "function Hold takes nothing returns nothing\n"
    " call ExecuteFunc(\"Fresh\")\n"
    " call PauseGame(true)\n"
    " call TriggerSleepAction(0.95)\n"
    " set order = order*10 + 4\n"
    " call PauseGame(false)\n"
    "endfunction\n"
    "function Start takes nothing returns nothing\n"
    " call ExecuteFunc(\"Hold\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " call TimerStart(clock, 10.0, false, null)\n"
    " call TimerStart(CreateTimer(), 0.025, true, function Tick)\n"
    " call TimerStart(CreateTimer(), 0.4, false, function Start)\n"
    " call TriggerSleepAction(0.7)\n"
    " set order = order*10 + 1\n"
    " call TriggerSleepAction(0.55)\n"
    " set order = order*10 + 3\n"
    "endfunction\n"
    "function Still takes nothing returns nothing\n"
    " call BJassAssert(order == 0, I2S(order))\n"
    "endfunction\n"
    "function Older takes nothing returns nothing\n"
    " call BJassAssert(order == 1, I2S(order))\n"
    "endfunction\n"
    "function Both takes nothing returns nothing\n"
    " call BJassAssert(order == 12, I2S(order))\n"
    "endfunction\n"
    "function Released takes nothing returns nothing\n"
    " call BJassAssert(order == 1234, I2S(order))\n"
    " call BJassAssert(ticks == 16 and TimerGetElapsed(clock) == 0.4, I2S(ticks))\n"
    "endfunction\n"
    "function Running takes nothing returns nothing\n"
    " call BJassAssert(ticks == 20 and TimerGetElapsed(clock) == 0.5, I2S(ticks))\n"
    "endfunction\n";

TEST(wc3_jass_wake_clock, script_pause_keeps_waits_but_freezes_timers) {
    jw_begin(2);
    T_ASSERT(run_test_jass(jw_pause));
    jw_frames(4);
    T_ASSERT(level.script_paused);
    globals.PausedFrame(200);
    jw_check("Still");
    globals.PausedFrame(100);
    jw_check("Older");
    globals.PausedFrame(500);
    jw_check("Both");
    T_ASSERT(level.script_paused);
    globals.PausedFrame(200);
    T_ASSERT(!level.script_paused);
    jw_check("Released");
    jw_frames(1);
    jw_check("Running");
}

TEST(wc3_jass_wake_clock, menu_hold_freezes_even_a_script_pause) {
    jw_begin(2);
    T_ASSERT(run_test_jass(jw_pause));
    jw_frames(4);
    G_SetClientConnected(g_edicts, true);
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, true);
    globals.PausedFrame(7000);
    jw_check("Still");
    T_ASSERT(level.script_paused);
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, false);
    globals.PausedFrame(1000);
    T_ASSERT(!level.script_paused);
    jw_check("Released");
    G_SetClientConnected(g_edicts, false);
}

/* The pause request at .540 stopped 1.29.2 at .550 before the 22nd pulse. The .590 marker could
 * not run until the sleeping script released the pause, even though all three share a game frame. */
TEST(wc3_jass_wake_clock, pause_between_timer_expiries) {
    jw_begin(2);
    T_ASSERT(run_test_jass(
        "globals\n"
        " timer clock = CreateTimer()\n"
        " integer count = 0\n"
        " integer state = 0\n"
        "endglobals\n"
        "function Tick takes nothing returns nothing\n"
        " set count = count + 1\n"
        "endfunction\n"
        "function Marker takes nothing returns nothing\n"
        " set state = state*10 + 2\n"
        " call BJassAssert(TimerGetElapsed(clock) == 0.59, R2S(TimerGetElapsed(clock)))\n"
        "endfunction\n"
        "function Hold takes nothing returns nothing\n"
        " call TimerStart(CreateTimer(),0.05,false,function Marker)\n"
        " call PauseGame(true)\n"
        " call TriggerSleepAction(0.15)\n"
        " call BJassAssert(TimerGetElapsed(clock) == 0.55 and count == 21, I2S(count))\n"
        " set state = state*10 + 1\n"
        " call PauseGame(false)\n"
        "endfunction\n"
        "function Start takes nothing returns nothing\n"
        " call ExecuteFunc(\"Hold\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(clock,10.0,false,null)\n"
        " call TimerStart(CreateTimer(),0.025,true,function Tick)\n"
        " call TimerStart(CreateTimer(),0.54,false,function Start)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        " call BJassAssert(state == 12, I2S(state))\n"
        "endfunction\n"));
    jw_frames(6);
    T_ASSERT(level.script_paused);
    globals.PausedFrame(100);
    T_ASSERT(level.script_paused);
    globals.PausedFrame(100);
    T_ASSERT(!level.script_paused);
    jw_frames(1);
    jw_check("Check");
}
#endif
