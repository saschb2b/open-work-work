#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"

typedef struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    double (*clock)(void);
    TimerDialog_t binding;
} dialogClockFixture_t;

static double dialog_clock_ms;
static char dialog_clock_texts[4][32];
static uint32_t dialog_clock_text_count;

static double dialog_clock_now(void) { return dialog_clock_ms; }

static void dialog_clock_capture(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME || !data ||
        dialog_clock_text_count >= sizeof(dialog_clock_texts) / sizeof(dialog_clock_texts[0])) return;
    uiFrame_t const *frame = data;
    if (frame->flags.type != FT_STRING && frame->flags.type != FT_TEXT) return;
    strlcpy(dialog_clock_texts[dialog_clock_text_count++], frame->text ? frame->text : "",
            sizeof(dialog_clock_texts[0]));
}

static void dialog_clock_unicast(edict_t *ent) { (void)ent; }

static dialogClockFixture_t dialog_clock_setup(void) {
    dialogClockFixture_t saved = { gi.Write, gi.unicast, gi.MonotonicMilliseconds, hud.timer_dialog };
    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    UI_LoadHudCorner();
    UI_LoadHudTimerDialogs();
    gi.Write = dialog_clock_capture;
    gi.unicast = dialog_clock_unicast;
    gi.MonotonicMilliseconds = dialog_clock_now;
    dialog_clock_ms = 1000.0;
    return saved;
}

static void dialog_clock_finish(dialogClockFixture_t saved) {
    G_SetClientConnected(&g_edicts[0], false);
    gi.Write = saved.write;
    gi.unicast = saved.unicast;
    gi.MonotonicMilliseconds = saved.clock;
    hud.timer_dialog = saved.binding;
}

static bool dialog_clock_start(void) {
    return run_test_jass_reforged(
        "globals\n"
        "  timerdialog changed = null\n"
        "endglobals\n"
        "function SetShort takes nothing returns nothing\n"
        "  call TimerDialogSetRealTimeRemaining(changed, 2.5)\n"
        "endfunction\n"
        "function SetZero takes nothing returns nothing\n"
        "  call TimerDialogSetRealTimeRemaining(changed, 0.0)\n"
        "endfunction\n"
        "function SetNegative takes nothing returns nothing\n"
        "  call TimerDialogSetRealTimeRemaining(changed, -1.0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer bound = CreateTimer()\n"
        "  local timerdialog control = CreateTimerDialog(bound)\n"
        "  set changed = CreateTimerDialog(bound)\n"
        "  call TimerStart(bound, 80.0, false, null)\n"
        "  call TimerDialogSetTitle(control, \"Control\")\n"
        "  call TimerDialogSetTitle(changed, \"Override\")\n"
        "  call TimerDialogDisplay(control, true)\n"
        "  call TimerDialogDisplay(changed, true)\n"
        "  call TimerDialogSetRealTimeRemaining(changed, 125.5)\n"
        "  call BJassAssert(TimerGetRemaining(bound) == 80.0, \"bound timer is unchanged\")\n"
        "endfunction\n");
}

static void dialog_clock_draw(bool paused, cstring_t control, cstring_t changed) {
    dialog_clock_text_count = 0;
    if (paused) G_PausedFrame(FRAMETIME);
    else G_UpdateTimerDialogs();
    T_EQ(dialog_clock_text_count, 4);
    /* Each fixture frame writes its value, then its title. */
    T_STREQ(dialog_clock_texts[0], control);
    T_STREQ(dialog_clock_texts[2], changed);
}

static void dialog_clock_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
}

TEST(wc3_timer_dialog_real_time, override_advances_independently_and_reused_slot_tracks_its_new_timer) {
    dialogClockFixture_t saved = dialog_clock_setup();
    bool const started = dialog_clock_start();
    T_ASSERT(started);
    if (!started) {
        dialog_clock_finish(saved);
        return;
    }

    gtimer_t *bound = &level.timers[0];
    timerdialog_t *changed = &level.timer_dialogs[1];
    dialog_clock_draw(false, "00:01:20", "00:02:05");
    G_TimerPause(bound);
    dialog_clock_ms += 3000.0;
    dialog_clock_draw(true, "00:01:20", "00:02:02");
    T_EQ(G_TimerRemaining(bound), G_TimerTicks(80.0f));

    G_TimerStart(bound, G_TimerTicks(45.0f), false, NULL);
    dialog_clock_draw(false, "00:00:45", "00:02:02");
    dialog_clock_call("SetShort");
    dialog_clock_draw(false, "00:00:45", "00:00:02");
    dialog_clock_ms += 3000.0;
    dialog_clock_draw(true, "00:00:45", "00:00:00");
    dialog_clock_text_count = 0;
    dialog_clock_ms += 1000.0;
    G_PausedFrame(FRAMETIME);
    T_EQ(dialog_clock_text_count, 0);

    dialog_clock_call("SetZero");
    dialog_clock_draw(false, "00:00:45", "");
    dialog_clock_call("SetShort");
    dialog_clock_draw(false, "00:00:45", "00:00:02");
    dialog_clock_call("SetNegative");
    dialog_clock_draw(false, "00:00:45", "");

    G_FreeTimerDialog(changed);
    gtimer_t *replacement = G_AllocJassTimer();
    G_TimerStart(replacement, G_TimerTicks(55.0f), false, NULL);
    T_EQ(G_AllocTimerDialog(replacement), changed);
    G_SetTimerDialogVisible(changed, NULL, true);
    dialog_clock_draw(false, "00:00:45", "00:00:55");
    T_EQ(G_TimerRemaining(bound), G_TimerTicks(45.0f));
    dialog_clock_finish(saved);
}

TEST(wc3_timer_dialog_real_time, reload_draws_the_original_bound_timer) {
    dialogClockFixture_t saved = dialog_clock_setup();
    bool const started = dialog_clock_start();
    T_ASSERT(started);
    if (started) {
        cstring_t path = Test_TempPath("wc3-timer-dialog-real-time.sav");
        T_ASSERT(WriteGame(path));
        dialog_clock_ms += 2000.0;
        T_ASSERT(ReadGame(path));
        T_EQ(level.timer_dialogs[0].timer, &level.timers[0]);
        T_EQ(level.timer_dialogs[1].timer, &level.timers[0]);
        dialog_clock_draw(false, "00:01:20", "00:01:20");
    }
    dialog_clock_finish(saved);
}
#endif
