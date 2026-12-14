#ifdef BZ_TESTS
/* A timer dialog's title ends where its time begins, cut with "..." when too long. Measured 2026-12-14 in 1.29.2 at
 * 1280x720 (probe tools/parity/probes/timer-dialog-title.j): "Next Payload Spawning:" drew "Next Payload ..." and a
 * longer title "A much longer ti...", both ending at about the left edge of the time's 0.06 box, never over the time.
 * We drew the whole title on TimerDialog.fdf's own title box, which reaches 0.01 inside the time's right edge, so
 * Footmen Frenzy FFA's "Next Payload Spawning:" ran into "00:04:59" (docs/games/warcraft-3/timer-dialogs.md). */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define TDT_MAX_FRAMES 16 // frames one timer-dialog layer writes here; one dialog writes four

static struct { uiFrame_t frame; char text[64]; uint16_t flags; } tdt_frames[TDT_MAX_FRAMES];
static uint32_t tdt_count;

static void tdt_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || tdt_count == TDT_MAX_FRAMES) return;
    tdt_frames[tdt_count].frame = *frame;
    snprintf(tdt_frames[tdt_count].text, sizeof(tdt_frames[0].text), "%s", frame->text ? frame->text : "");
    tdt_frames[tdt_count++].flags = frame->buffer.size >= sizeof(uiLabel_t) ? ((uiLabel_t const *)frame->buffer.data)->flags : 0;
}

static void tdt_unicast(edict_t *ent) { (void)ent; }

static int32_t tdt_find(cstring_t text) {
    FOR_LOOP(i, tdt_count) if (!strcmp(tdt_frames[i].text, text)) return (int32_t)i;
    return -1;
}

TEST(wc3_timer_dialog_title, a_long_title_ends_with_dots_where_the_time_begins) {
    gtimer_t timer = { .remaining = 299u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    TimerDialog_t const saved = hud.timer_dialog;
    timerdialog_t *dialog;
    int32_t title, value;

    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    UI_LoadHudCorner();
    UI_LoadHudTimerDialogs();
    T_ASSERT(hud.timer_dialog.TimerDialogTitle && hud.timer_dialog.TimerDialogValue);
    dialog = G_AllocTimerDialog(&timer);
    T_ASSERT(dialog);
    dialog->title_set = true;
    strlcpy(dialog->title, "Next Payload Spawning:", sizeof(dialog->title));
    G_SetTimerDialogVisible(dialog, G_GetPlayerByNumber(g_edicts[0].client->ps.number), true);
    tdt_count = 0;
    gi.Write = tdt_write, gi.unicast = tdt_unicast;
    UI_WriteTimerDialogs(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;

    title = tdt_find("Next Payload Spawning:"), value = tdt_find("00:04:59");
    T_ASSERT(title >= 0 && value >= 0);
    /* The client cuts the title with "..." to its frame; the game sends the whole title. */
    T_ASSERT(tdt_frames[title].flags & UILABEL_ELLIPSIS);
    T_ASSERT(!(tdt_frames[value].flags & UILABEL_ELLIPSIS));
    /* Its right edge is the time box's left edge, its left edge still the file's 0.01 inside the dialog. */
    T_ASSERT(tdt_frames[title].frame.points.x[FPP_MAX].used);
    T_EQ(tdt_frames[title].frame.points.x[FPP_MAX].relativeTo, tdt_frames[value].frame.number);
    T_EQ(tdt_frames[title].frame.points.x[FPP_MAX].targetPos, FPP_MIN);
    T_EQ(tdt_frames[title].frame.points.x[FPP_MAX].offset, 0);
    T_ASSERT(tdt_frames[title].frame.points.x[FPP_MIN].used);
    T_EQ(tdt_frames[title].frame.points.x[FPP_MIN].targetPos, FPP_MIN);

    FOR_LOOP(i, MAX_TIMERDIALOGS) G_FreeTimerDialog(&level.timer_dialogs[i]);
    level.timer_dialog_dirty_clients = 0;
    hud.timer_dialog = saved;
}
#endif
