#ifdef BZ_TESTS
/* 1.29.2 draws a timer dialog at its TimerDialog.fdf width (0.17) whatever its title: a probe map's "Short" and
 * "Long" dialogs both drew 0.17-wide boxes, title at the left inset and time at the right. We sized the box to its
 * text (about 0.09 for "Short 00:01:08") and moved both labels to our own 0.006 inset. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static uiFrame_t tdw_frames[16];
static uint32_t tdw_count;

static void tdw_write(pfWriteType_t type, void const *data) {
    if (type == PF_UIFRAME && data && tdw_count < sizeof(tdw_frames) / sizeof(tdw_frames[0])) tdw_frames[tdw_count++] = *(uiFrame_t const *)data;
}

static void tdw_unicast(edict_t *ent) { (void)ent; }

static uiFrame_t const *tdw_find_width(float width) {
    FOR_LOOP(i, tdw_count) if (fabsf(tdw_frames[i].size.width - width) < 0.0005f) return &tdw_frames[i];
    return NULL;
}

TEST(wc3_timer_dialog_width, the_dialog_keeps_its_fdf_width_and_insets) {
    TimerDialog_t old_bind = hud.timer_dialog;
    timerdialog_t old_dialog = level.timer_dialogs[0];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gtimer_t timer = { .remaining = 65u * 1000u };
    uiFrame_t const *root, *value;

    setup_test_world();
    UI_LoadHudTimerDialogs();
    T_NOT_NULL(hud.timer_dialog.TimerDialog);
    level.timer_dialogs[0] = (timerdialog_t){ .inuse = true, .visible_clients = 1u, .timer = &timer, .title_set = true };
    strlcpy(level.timer_dialogs[0].title, "Short", sizeof(level.timer_dialogs[0].title));
    tdw_count = 0;
    gi.Write = tdw_write; gi.unicast = tdw_unicast;
    UI_WriteTimerDialogs(&g_edicts[0]);
    gi.Write = old_write; gi.unicast = old_unicast;
    hud.timer_dialog = old_bind;
    level.timer_dialogs[0] = old_dialog;

    root = tdw_find_width(0.183f);
    value = tdw_find_width(0.061f);
    T_NOT_NULL(root);
    T_NOT_NULL(value);
    FOR_LOOP(i, tdw_count) T_ASSERT(!(tdw_frames[i].flagsvalue & UIFLAG_SIZE_TO_CONTENT));
    if (value) T_STREQ(value->text, "00:01:05");
}

#endif
