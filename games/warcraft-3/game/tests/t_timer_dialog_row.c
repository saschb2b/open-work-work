#ifdef BZ_TESTS
/* 1.29.2 draws every displayed timer dialog in one row at the top right (issue #474): a probe map with a 90 s
 * "Short" dialog displayed first and a 3725 s "Long" one showed "Short" rightmost and "Long" to its left, each at the
 * stock TimerDialog.fdf width, a pitch of one width with no gap, both on the same top edge. We drew only the lowest
 * visible slot. The fixture TimerDialog.fdf is 0.163 wide so the pitch is read from the file. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

void setup_test_world(void);

#define TDR_MAX_FRAMES 32 // frames one timer-dialog layer writes in these tests

static uiFrame_t tdr_frames[TDR_MAX_FRAMES];
static char tdr_texts[TDR_MAX_FRAMES][32];
static uint32_t tdr_frame_count, tdr_unicasts;

static void tdr_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME || !data || tdr_frame_count >= TDR_MAX_FRAMES) return;
    tdr_frames[tdr_frame_count] = *(uiFrame_t const *)data;
    snprintf(tdr_texts[tdr_frame_count], sizeof(tdr_texts[0]), "%s",
             tdr_frames[tdr_frame_count].text ? tdr_frames[tdr_frame_count].text : "");
    tdr_frames[tdr_frame_count].text = NULL;
    tdr_frame_count++;
}

static void tdr_unicast(edict_t *ent) { (void)ent; tdr_unicasts++; }

typedef struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    TimerDialog_t binding;
} tdrSaved_t;

static tdrSaved_t tdr_install(void) {
    tdrSaved_t saved = { gi.Write, gi.unicast, hud.timer_dialog };
    UI_LoadHudCorner();
    UI_LoadHudTimerDialogs();
    tdr_frame_count = tdr_unicasts = 0;
    gi.Write = tdr_write;
    gi.unicast = tdr_unicast;
    return saved;
}

static void tdr_restore(tdrSaved_t saved) {
    gi.Write = saved.write;
    gi.unicast = saved.unicast;
    hud.timer_dialog = saved.binding;
    FOR_LOOP(i, MAX_TIMERDIALOGS) G_FreeTimerDialog(&level.timer_dialogs[i]);
    level.timer_dialog_dirty_clients = 0;
}

/* A displayed dialog for the player of g_edicts[0], titled, created in slot order as CreateTimerDialog does. */
static timerdialog_t *tdr_dialog(gtimer_t *timer, cstring_t title) {
    timerdialog_t *dialog = G_AllocTimerDialog(timer);
    if (!dialog) return NULL;
    dialog->title_set = true;
    strlcpy(dialog->title, title, sizeof(dialog->title));
    G_SetTimerDialogVisible(dialog, G_GetPlayerByNumber(g_edicts[0].client->ps.number), true);
    return dialog;
}

/* The written dialog roots (FT_FRAME), in write order. */
static uint32_t tdr_roots(uiFrame_t const **out, uint32_t max) {
    uint32_t count = 0;
    FOR_LOOP(i, tdr_frame_count) if (tdr_frames[i].flags.type == FT_FRAME && count < max) out[count++] = &tdr_frames[i];
    return count;
}

static uiFrame_t const *tdr_text(cstring_t text) {
    FOR_LOOP(i, tdr_frame_count) if (!strcmp(tdr_texts[i], text)) return &tdr_frames[i];
    return NULL;
}

static int32_t tdr_used_x(uiFrame_t const *frame) {
    FOR_LOOP(i, FPP_COUNT) if (frame->points.x[i].used) return frame->points.x[i].offset;
    return INT32_MIN;
}

static int32_t tdr_used_y(uiFrame_t const *frame) {
    FOR_LOOP(i, FPP_COUNT) if (frame->points.y[i].used) return frame->points.y[i].offset;
    return INT32_MIN;
}

TEST(wc3_timer_dialog_row, every_displayed_dialog_is_drawn_side_by_side_first_one_rightmost) {
    gtimer_t short_timer = { .remaining = 39u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    gtimer_t long_timer = { .remaining = 3674u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    uiFrame_t const *roots[4];
    uiFrame_t const *short_title, *long_title, *short_value, *long_value;
    tdrSaved_t saved;

    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    saved = tdr_install();
    T_ASSERT(hud.timer_dialog.TimerDialog);
    T_ASSERT(tdr_dialog(&short_timer, "Short"));
    T_ASSERT(tdr_dialog(&long_timer, "Long"));

    UI_WriteTimerDialogs(&g_edicts[0]);

    gi.Write = saved.write;
    T_EQ(tdr_unicasts, 1);
    T_EQ(tdr_roots(roots, 4), 2);
    T_NE(roots[0]->number, roots[1]->number);
    /* Each at the file's own width, not sized to its text. */
    T_FEQ(roots[0]->size.width, 0.163f, 0.0001f);
    T_FEQ(roots[1]->size.width, 0.163f, 0.0001f);
    T_ASSERT(!(roots[0]->flagsvalue & UIFLAG_SIZE_TO_CONTENT));
    /* One row: the same top edge, the second one a whole width to the left, no gap. */
    T_EQ(tdr_used_y(roots[0]), tdr_used_y(roots[1]));
    T_ASSERT(abs((tdr_used_x(roots[0]) - tdr_used_x(roots[1])) - (int32_t)(0.163f * UI_FRAMEPOINT_SCALE)) <= 1);
    /* The first displayed ("Short") is the rightmost one, and each title and time sits in its own dialog. */
    short_title = tdr_text("Short");
    long_title = tdr_text("Long");
    short_value = tdr_text("00:00:39");
    long_value = tdr_text("01:01:14");
    T_ASSERT(short_title && long_title && short_value && long_value);
    T_NE(short_title->parent, long_title->parent);
    T_EQ(short_title->parent, roots[0]->number);
    T_EQ(long_title->parent, roots[1]->number);
    T_EQ(short_value->parent, roots[0]->number);
    T_EQ(long_value->parent, roots[1]->number);
    tdr_restore(saved);
}

TEST(wc3_timer_dialog_row, a_tick_of_any_displayed_dialog_resends_the_row) {
    gtimer_t first_timer = { .remaining = 90u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    gtimer_t second_timer = { .remaining = 3725u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    tdrSaved_t saved;

    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    saved = tdr_install();
    T_ASSERT(tdr_dialog(&first_timer, "Short"));
    T_ASSERT(tdr_dialog(&second_timer, "Long"));

    G_UpdateTimerDialogs();
    T_EQ(tdr_unicasts, 1);

    /* No whole second changed: nothing is resent. */
    tdr_unicasts = 0;
    first_timer.remaining -= 100u * TIMER_TICKS_PER_MS;
    G_UpdateTimerDialogs();
    T_EQ(tdr_unicasts, 0);

    /* Only the second dialog crosses a second: the row is resent all the same. */
    second_timer.remaining -= 1000u * TIMER_TICKS_PER_MS;
    G_UpdateTimerDialogs();
    T_EQ(tdr_unicasts, 1);
    tdr_restore(saved);
}

TEST(wc3_timer_dialog_row, the_leaderboard_stays_one_dialog_row_below) {
    gtimer_t first_timer = { .remaining = 90u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    gtimer_t second_timer = { .remaining = 3725u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    uint32_t player;
    tdrSaved_t saved;

    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    saved = tdr_install();
    player = g_edicts[0].client->ps.number;
    T_ASSERT(tdr_dialog(&first_timer, "Short"));
    T_ASSERT(tdr_dialog(&second_timer, "Long"));

    T_FEQ(UI_TimerDialogLeaderboardOffset(player), 0.027f + BZ_WC3_HUD_TIMER_DIALOG_STACK_GAP, 0.0001f);
    tdr_restore(saved);
}

#endif
