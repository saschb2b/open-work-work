/*
 * hud_timer_dialog.c — Warcraft III TimerDialog presentation.
 *
 * Timer state and JASS handle lifetime live in g_timer.c.  This file owns only
 * the stock TimerDialog.fdf presentation and the dedicated layout layer used to
 * refresh its title/value without resending unrelated HUD panels.
 */

#include "hud_local.h"

static timerdialog_t *UI_VisibleTimerDialog(uint32_t player_num) {
    if (player_num >= MAX_CLIENTS) return NULL;
    FOR_LOOP(i, MAX_TIMERDIALOGS) {
        timerdialog_t *dialog = &level.timer_dialogs[i];
        if (dialog->inuse && (dialog->visible_clients & (1u << player_num))) return dialog;
    }
    return NULL;
}

/* The dialogs stand in one row, so the leaderboard below them is one dialog high however many there are. */
float UI_TimerDialogLeaderboardOffset(uint32_t client_num) {
    if (!UI_VisibleTimerDialog(client_num) || !hud.timer_dialog.TimerDialog) return 0.0f;
    return hud.timer_dialog.TimerDialog->Height + BZ_WC3_HUD_TIMER_DIALOG_STACK_GAP;
}

/* How far the viewer's dialog row reaches in from the screen's right edge (hud.corner), 0 when it sees none: each
 * dialog stands a whole width left of the one before (UI_WriteTimerDialog). */
float UI_TimerDialogRowWidth(uint32_t player_num) {
    uint32_t count = 0;
    if (player_num >= MAX_CLIENTS || !hud.timer_dialog.TimerDialog) return 0.0f;
    FOR_LOOP(i, MAX_TIMERDIALOGS)
        count += level.timer_dialogs[i].inuse && (level.timer_dialogs[i].visible_clients & (1u << player_num));
    return count ? HUD_HERO_SHORTCUT_EDGE_X + count * hud.timer_dialog.TimerDialog->Width : 0.0f;
}

/* 1.29.2 hangs the boards below the dialog row only when it laid them out while a dialog showed; a dialog shown over
 * boards already drawn overlaps them (#485, g_board_layout.c). */
float UI_BoardsBelowTimerOffset(gameClient_t const *client) {
    uint32_t const bit = 1u << (uint32_t)(client - game.clients);
    return level.boards_below_timer_clients & bit ? UI_TimerDialogLeaderboardOffset(client->ps.number) : 0.0f;
}

void UI_LoadHudTimerDialogs(void) {
    if (!TimerDialog_Load(&hud.timer_dialog)) {
        fprintf(stderr, "WC3 HUD: missing TimerDialog.fdf\n");
        return;
    }
    /* The root is placed per dialog when written (UI_WriteTimerDialog); its children keep the file's anchors. */
    if (hud.timer_dialog.TimerDialog) {
        memset(&hud.timer_dialog.TimerDialog->Points, 0, sizeof(hud.timer_dialog.TimerDialog->Points));
        hud.timer_dialog.TimerDialog->AnyPointsSet = false;
    }
    if (hud.timer_dialog.TimerDialogTitle) {
        strlcpy(hud.timer_dialog_default_title,
                hud.timer_dialog.TimerDialogTitle->Text ? hud.timer_dialog.TimerDialogTitle->Text : "",
                sizeof(hud.timer_dialog_default_title));
        hud.timer_dialog_default_title_color = hud.timer_dialog.TimerDialogTitle->Color;
    }
    if (hud.timer_dialog.TimerDialogValue)
        hud.timer_dialog_default_time_color = hud.timer_dialog.TimerDialogValue->Color;
}

/* One stock TimerDialog tree for `dialog`, the `column`-th from the right. 1.29.2 draws every displayed dialog at the
 * file's own width in one row, the first displayed rightmost and each next one a whole width to its left (issue
 * #474); the top edge is the first Hero shortcut's, the right edge its inset mirrored. Writing the same frameDef_t
 * tree again gives it new frame numbers, and its children resolve their parent and anchors to the latest copy. */
static void UI_WriteTimerDialog(timerdialog_t const *dialog, uint32_t column) {
    TimerDialog_t const *td = &hud.timer_dialog;
    cstring_t title = dialog->title_set ? dialog->title : hud.timer_dialog_default_title;
    char value[32];

    UI_SetPoint(td->TimerDialog, FRAMEPOINT_TOPRIGHT, &hud.corner, FRAMEPOINT_TOPRIGHT,
                -(HUD_HERO_SHORTCUT_EDGE_X + column * td->TimerDialog->Width), -HUD_HERO_SHORTCUT_TOP_Y);
    UI_SetTextPointer(td->TimerDialogTitle, title && *title ? title : " ");
    td->TimerDialogTitle->Color = dialog->title_color_set ? dialog->title_color : hud.timer_dialog_default_title_color;
    td->TimerDialogValue->Color = dialog->time_color_set ? dialog->time_color : hud.timer_dialog_default_time_color;
    G_FormatTimerDialogValue(dialog->timer, value, sizeof(value));
    UI_SetText(td->TimerDialogValue, "%s", value);
    UI_WriteFrameWithChildren(td->TimerDialog, &hud.corner);
}

void UI_WriteTimerDialogs(edict_t *ent) {
    TimerDialog_t const *td = &hud.timer_dialog;
    uint32_t player_num, column = 0;

    if (!ent || !ent->client) return;
    player_num = ent->client->ps.number;
    if (!UI_VisibleTimerDialog(player_num) || !td->TimerDialog || !td->TimerDialogTitle || !td->TimerDialogValue) {
        UI_ClearLayer(ent, WC3_LAYER_TIMERDIALOG);
        return;
    }
    UI_SetHidden(td->TimerDialog, false);
    UI_SetHidden(td->TimerDialogTitle, false);
    UI_SetHidden(td->TimerDialogValue, false);
    UI_SetCurrentClient(ent->client);
    UI_WriteStart(WC3_LAYER_TIMERDIALOG);
    UI_WriteFrame(&hud.corner);
    FOR_LOOP(i, MAX_TIMERDIALOGS) {
        timerdialog_t const *dialog = &level.timer_dialogs[i];
        if (dialog->inuse && (dialog->visible_clients & (1u << player_num))) UI_WriteTimerDialog(dialog, column++);
    }
    UI_WriteEnd(ent);
    UI_SetCurrentClient(NULL);
}
