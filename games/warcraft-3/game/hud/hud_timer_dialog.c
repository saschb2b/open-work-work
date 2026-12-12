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

float UI_TimerDialogLeaderboardOffset(uint32_t client_num) {
    if (!UI_VisibleTimerDialog(client_num) || !hud.timer_dialog.TimerDialog) return 0.0f;
    return hud.timer_dialog.TimerDialog->Height + BZ_WC3_HUD_TIMER_DIALOG_STACK_GAP;
}

void UI_LoadHudTimerDialogs(void) {
    if (!TimerDialog_Load(&hud.timer_dialog)) {
        fprintf(stderr, "WC3 HUD: missing TimerDialog.fdf\n");
        return;
    }

    /* Align the timer with the first Hero shortcut vertically, mirrored to the
     * opposite screen edge of the full-width corner anchor. */
    if (hud.timer_dialog.TimerDialog) {
        memset(&hud.timer_dialog.TimerDialog->Points, 0,
               sizeof(hud.timer_dialog.TimerDialog->Points));
        hud.timer_dialog.TimerDialog->AnyPointsSet = false;
        UI_SetPoint(hud.timer_dialog.TimerDialog,
                    FRAMEPOINT_TOPRIGHT, &hud.corner, FRAMEPOINT_TOPRIGHT,
                    -HUD_HERO_SHORTCUT_EDGE_X, -HUD_HERO_SHORTCUT_TOP_Y);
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

void UI_WriteTimerDialogs(edict_t *ent) {
    timerdialog_t *dialog;
    cstring_t title;
    char value[32];
    uint32_t player_num;

    if (!ent || !ent->client) return;
    player_num = ent->client->ps.number;
    dialog = UI_VisibleTimerDialog(player_num);
    if (!dialog || !hud.timer_dialog.TimerDialog || !hud.timer_dialog.TimerDialogTitle ||
        !hud.timer_dialog.TimerDialogValue) {
        WC3_TIMERDIALOG_LOG("hud clear player=%u client_edict=%u dialog=%d frame=%d title=%d value=%d\n",
                            (unsigned)player_num, (unsigned)ent->s.number, dialog != NULL,
                            hud.timer_dialog.TimerDialog != NULL,
                            hud.timer_dialog.TimerDialogTitle != NULL,
                            hud.timer_dialog.TimerDialogValue != NULL);
        UI_ClearLayer(ent, WC3_LAYER_TIMERDIALOG);
        return;
    }

    UI_SetHidden(hud.timer_dialog.TimerDialog, false);
    UI_SetHidden(hud.timer_dialog.TimerDialogTitle, false);
    UI_SetHidden(hud.timer_dialog.TimerDialogValue, false);

    title = dialog->title_set ? dialog->title : hud.timer_dialog_default_title;
    UI_SetTextPointer(hud.timer_dialog.TimerDialogTitle, title && *title ? title : " ");
    hud.timer_dialog.TimerDialogTitle->Color = dialog->title_color_set
        ? dialog->title_color : hud.timer_dialog_default_title_color;
    hud.timer_dialog.TimerDialogValue->Color = dialog->time_color_set
        ? dialog->time_color : hud.timer_dialog_default_time_color;
    G_FormatTimerDialogValue(dialog->timer, value, sizeof(value));
    UI_SetText(hud.timer_dialog.TimerDialogValue, "%s", value);

    UI_SetCurrentClient(ent->client);
    UI_WriteStart(WC3_LAYER_TIMERDIALOG);
    UI_WriteFrame(&hud.corner);
    /* The frame keeps TimerDialog.fdf's own width and label insets: 1.29.2 drew "Short" and "Long" dialogs both
     * 0.17 wide. It was sized to its text before (about 0.09 for "Short 00:01:08"). */
    UI_WriteFrameWithChildren(hud.timer_dialog.TimerDialog, &hud.corner);
    UI_WriteEnd(ent);
    if ((G_TimerRemaining(dialog->timer) / 1000u) % 30u == 0)
        WC3_TIMERDIALOG_LOG("hud write player=%u client_edict=%u remaining_ms=%u title=\"%s\" value=%s layer=%d\n",
                            (unsigned)player_num, (unsigned)ent->s.number,
                            (unsigned)G_TimerRemaining(dialog->timer),
                            title && *title ? title : " ", value, WC3_LAYER_TIMERDIALOG);
    UI_SetCurrentClient(NULL);
}
