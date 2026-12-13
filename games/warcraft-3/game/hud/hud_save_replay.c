/*
 * hud_save_replay.c - the score screen's Save Replay panel and its Yes/No box (issue #843), as 1.29.2 showed them
 * (docs/architecture/replays.md#save-replay): ScoreScreen.fdf's SaveReplayPanel over the score screen, the replays
 * folder's replays newest first in MapListBox's chooser, a click on one filling the name box; the box asking before
 * an overwrite or a delete is Glue\DialogWar3.fdf's with its question icon. The commands are g_score_replay.c's.
 */

#include "hud_local.h"
#include "../generated/dialog_war3.h"

#define REPLAY_LIST_TEXT 8192 // bytes; the panel's `name\tname` rows, some 120 names of 32 characters
#define REPLAY_ASK_ICON "UI\\Widgets\\Glues\\dialogbox-question.blp" // DialogWar3's icon for a question, as the glue's

typedef struct {
    char text[REPLAY_LIST_TEXT];
    uint32_t used;
} replayRows_t;

/* One row per replay, its name shown and submitted; the folders (Autosaved) are left to #843's second part. */
static void ReplayAddRow(cstring_t name, void *context) {
    replayRows_t *rows = context;
    uint32_t const room = sizeof(rows->text) - rows->used;
    int written;
    if (!UI_FileNameSafe(name)) {
        fprintf(stderr, "WC3 replay: the Save Replay list leaves out \"%s\", not a name it can submit\n", name);
        return;
    }
    written = snprintf(rows->text + rows->used, room, "%s%s\t%s", rows->used ? "\n" : "", name, name);
    if (written < 0 || (uint32_t)written >= room) {
        rows->text[rows->used] = '\0';
        fprintf(stderr, "WC3 replay: the Save Replay list is full; \"%s\" left out\n", name);
        return;
    }
    rows->used += (uint32_t)written;
}

/* The panel's frames, bound and its chooser made once a level (UI_ResetHud clears them with the templates). */
static bool ReplayPanelReady(void) {
    SaveReplayPanel_t *p = &hud.replay_panel;
    if (p->SaveReplayPanel) return true;
    if (!SaveReplayPanel_Load(p) || !UI_MakeFileList(&MAKE(uiFileList_t, .list = &hud.replay_list,
            .art = &hud.replay_list_art, .slot = p->ReplayListFrame, .edit = p->SaveReplayFileEditBox,
            .text = p->SaveReplayFileEditBoxText, .name = "SaveReplayFileList"))) {
        fprintf(stderr, "WC3 replay: ScoreScreen.fdf's SaveReplayPanel did not load; no Save Replay panel\n");
        memset(p, 0, sizeof(*p));
        return false;
    }
    /* Its FDF centres it on ScoreScreenFrame, which fills the screen but is another window's. */
    UI_CenterFrame(p->SaveReplayPanel);
    UI_SetOnClick(p->SaveReplaySaveButton, "scorescreen_replay_save \"{SaveReplayFileEditBox}\"");
    UI_SetOnClick(p->SaveReplayDeleteButton, "scorescreen_replay_delete \"{SaveReplayFileList}\"");
    UI_SetOnClick(p->SaveReplayCancelButton, UI_WINDOW_CLOSE_ACTION);
    /* 1.29.2 greyed Save until the box held a name and Delete until a replay was selected, and Enter in the box
     * saved; the client keeps both up to date as the viewer types and picks (uiEditBox_t, uiListBox_t). */
    p->SaveReplayFileEditBox->Edit.EnterTarget = p->SaveReplayFileEditBox->Edit.Enables = p->SaveReplaySaveButton;
    hud.replay_list.ListBox.Enables = p->SaveReplayDeleteButton;
    return true;
}

/* The panel over the viewer's score screen with the replays as they are now and `name` in its name box. */
bool UI_ShowSaveReplay(edict_t *ent, cstring_t name) {
    replayRows_t rows = { 0 };
    if (!ent || !ent->client) return false;
    UI_SetCurrentClient(ent->client); /* its decorated EscMenu art follows the viewer's race, as the game menu's */
    if (!ReplayPanelReady()) {
        UI_SetCurrentClient(NULL);
        return false;
    }
    gi.VisitCatalog(GAME_CATALOG_REPLAYS, ReplayAddRow, &rows);
    UI_SetText(&hud.replay_list, "%s", rows.text);
    UI_SetText(hud.replay_panel.SaveReplayFileEditBoxText, "%s", name ? name : "");
    UI_WriteWindowStart(&MAKE(uiWindowDef_t, .id = BZ_WC3_WINDOW_SAVE_REPLAY, .class_id = BZ_WC3_WINDOW_SAVE_REPLAY,
        .flags = UI_WINDOW_MODAL | UI_WINDOW_UNIQUE | UI_WINDOW_PRESENTATION | UI_WINDOW_FREE_CURSOR));
    UI_WriteFrameWithChildren(hud.replay_panel.SaveReplayPanel, NULL);
    UI_WriteFrame(&hud.replay_list);
    UI_WriteFrameWithChildren(hud.replay_list_art.MapListScrollBar, &hud.replay_list);
    UI_WriteWindowEnd(ent);
    UI_SetCurrentClient(NULL);
    return true;
}

void UI_HideSaveReplay(edict_t *ent) { UI_CloseWindow(ent, BZ_WC3_WINDOW_SAVE_REPLAY); }

/* The Yes/No box over the panel: GlobalStrings' `key` (OVERWRITE_REPLAY_MESSAGE, DELETE_REPLAY_MESSAGE) with the
 * replay's name for its %s. Yes closes the box and sends `yes`; No only closes it, leaving the panel as it was. */
bool UI_AskSaveReplay(edict_t *ent, cstring_t key, cstring_t name, cstring_t yes) {
    DialogWar3_t box;
    cstring_t message, at;
    if (!ent || !ent->client) return false;
    UI_SetCurrentClient(ent->client);
    UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf"); /* YES and NO resolve as DialogWar3.fdf loads */
    if (!DialogWar3_Load(&box)) {
        fprintf(stderr, "WC3 replay: Glue\\DialogWar3.fdf did not load; no %s box\n", key);
        UI_SetCurrentClient(NULL);
        return false;
    }
    message = UI_GetString(key), at = strstr(message, "%s");
    if (at) UI_SetText(box.DialogText, "%.*s%s%s", (int)(at - message), message, name, at + 2);
    else UI_SetText(box.DialogText, "%s", message);
    UI_CenterFrame(box.DialogWar3); /* the FDF gives it no anchor; the glue centred it on the screen */
    /* HACK: the FDF gives its DialogBackdrop no anchors, as GameSaveSplashDialog's (hud_save_splash.c); the client
     * draws a backdrop by its own bounds only, so it is pinned to the dialog's. */
    if (!box.DialogBackdrop->AnyPointsSet) UI_SetAllPoints(box.DialogBackdrop);
    /* A BACKDROP: its image is its background, as the glue's DialogWar3 sets it (menu_dialog.c). */
    box.DialogIcon->Backdrop.Background = UI_LoadTexture(REPLAY_ASK_ICON, false);
    UI_SetHidden(box.DialogButtonOKBackdrop, true);
    UI_SetHidden(box.DialogButtonYesBackdrop, false);
    UI_SetHidden(box.DialogButtonNoBackdrop, false);
    UI_SetOnClick(box.DialogButtonYes, UI_WINDOW_CLOSE_COMMAND_PREFIX "%s", yes);
    UI_SetOnClick(box.DialogButtonNo, UI_WINDOW_CLOSE_ACTION);
    UI_WriteWindow(ent, box.DialogWar3, &MAKE(uiWindowDef_t, .id = BZ_WC3_WINDOW_REPLAY_ASK,
        .class_id = BZ_WC3_WINDOW_REPLAY_ASK,
        .flags = UI_WINDOW_MODAL | UI_WINDOW_UNIQUE | UI_WINDOW_PRESENTATION | UI_WINDOW_FREE_CURSOR));
    UI_SetCurrentClient(NULL);
    return true;
}
