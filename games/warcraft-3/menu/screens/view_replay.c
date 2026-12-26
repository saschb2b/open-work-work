/*
 * view_replay.c — the View Replay screen (docs/replay-list.md).
 *
 * Retail 1.29.2's ViewReplayScreen.fdf: the folders and replays of <home>/replays in its file list (folders first, as
 * retail lists its Autosaved folder; replays newest first) and the selected replay's map in the map info pane. A
 * double click or Return opens a folder, whose first row "(up one level)" goes back. Below Number of Players it shows
 * what retail does not: how long the game ran, when it was played, and every player with race and team. The engine
 * lists and reads the files (replay_list.c); View Replay, Return or a double click on a replay runs `replay <name>`,
 * which client/cl_replay.c plays.
 *
 * Also ours (#2971): each row says map, players and length beside the name, a search box above the list finds a replay
 * in any folder, a pop-up sorts, and the row below says what Automatically Save Replays keeps and how it names it.
 */
#include <math.h>
#include <stdlib.h>
#include <time.h>

#include "../menu_dialog.h"
#include "../menu_local.h"
#include "../menu_screen.h"
#include "../replay_list.h"
#include "../generated/view_replay_screen.h"
#include "../generated/map_list_box.h"
#include "../generated/map_info_pane.h"

#define VR_KEY_ENTER 13 // the Return key (client/keys.h)
#define VR_KEY_ESCAPE 27 // the Escape key
#define VR_KEY_UP 140 // client/keys.h K_UPARROW
#define VR_KEY_DOWN 141 // client/keys.h K_DOWNARROW
#define VR_VISIBLE_ROWS 14 // rows; FileListFrame is 0.325 high and a row 0.019: retail's 16 less the search row above
#define VR_HEADERS_A_FRAME 8 // replays read in a frame, half a millisecond: 500 are in the list after a second
#define VR_PLAYERS_HEIGHT 0.15f // FDF units; the player lines below the rows, down to the OK button
#define VR_ROW_GAP 0.002f // FDF units; between the info rows, as the map browser's rows
#define VR_FILTER_HEIGHT 0.03f // FDF units; the search row along the top of the list, as the LAN create list's
#define VR_SORT_WIDTH 0.115f // FDF units; the sort pop-up fits "Longest First"
#define VR_SAVES_WIDTH 0.175f // FDF units; the pop-up of Automatically Save Replays fits "Named by map and players"

/* The rows below Number of Players: a label on the left, its value right-justified, as retail's own row; the player
 * lines follow them. */
enum { VR_ROW_LENGTH, VR_ROW_DATE, VR_NUM_ROWS };

/* The screen's frames (retail's ViewReplayScreen, with a MapListBox and a MapInfoPane in its containers) and the
 * replay shown. */
typedef struct {
    ViewReplayScreen_t f;
    MapListBox_t list_template, list_box;
    MapInfoPane_t pane_template, pane;
    frameDef_t *label[VR_NUM_ROWS], *value[VR_NUM_ROWS];
    frameDef_t *players;     /* one line per player: name, race and team */
    frameDef_t *note;        /* in the preview's box, why it is empty: no such map here, or another version's replay */
    frameDef_t *search, *sort, *saves; /* the search box, the sort's pop-up and that of Automatically Save Replays */
    uiMapListState_t list;
    replayListView_t view;   /* the folder shown, the search and the sort */
    replayHeader_t hdr;      /* the selected replay's header */
    bool readable;           /* hdr holds the selected replay: its version is this game's */
    uiMapListItem_t map;     /* the selected replay's map, as the map pane shows it */
    uiDialogWar3_t failed;   /* the box that says why a replay did not open (replay_failed.c) */
} viewReplay_t;

/* One of the screen's pop-ups: what its frames are called (UI_ClonePopupMenu), the command a choice runs with the
 * entry's index, and its entries. */
typedef struct {
    cstring_t name, command;
    uiPopupChoice_t const *items;
    uint32_t count;
} vrPopUp_t;

static cstring_t const vr_left[] = { "GameSettingsPanel", NULL };
/* The rows' labels, GlobalStrings keys: the game's length and when it was played. */
static cstring_t const vr_row_labels[VR_NUM_ROWS] = { "COLON_GAME_TIME", "COLON_GAME_CREATION_TIME" };
/* The left edges of a row's name, map, players and length, fractions of its width; the first leaves room for the icon,
 * the last fits "1:10:10" beside a scrollbar. */
static float const vr_columns[] = { 0.062f, 0.39f, 0.655f, 0.852f };

static uiPopupChoice_t const vr_sorts[] = {
    { "Newest First", REPLAY_SORT_NEWEST },
    { "By Map", REPLAY_SORT_MAP },
    { "Longest First", REPLAY_SORT_LONGEST },
};
/* sv_replay_autosave's values (common/replay_record.c). Options has the first two as retail's checkbox. */
static uiPopupChoice_t const vr_saves[] = {
    { "OFF", 0 }, /* the game's own word (GlobalStrings) */
    { "Named by date", 1 },
    { "Named by map and players", 2 },
};
static vrPopUp_t const vr_sort_popup = { "ReplaySort", "menu_replay_sort", vr_sorts, sizeof(vr_sorts) / sizeof(*vr_sorts) };
static vrPopUp_t const vr_saves_popup = { "ReplaySaves", "menu_replay_autosave", vr_saves, sizeof(vr_saves) / sizeof(*vr_saves) };

static viewReplay_t vr;

static bool ViewReplay_LoadScreen(void) {
    return UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf") &&
           UI_EnsureFDF("UI\\FrameDef\\Glue\\StandardTemplates.fdf") &&
           UI_EnsureFDF("UI\\FrameDef\\Glue\\OptionsMenu.fdf") && /* the pop-ups clone its ModelDetailMenu */
           ViewReplayScreen_Load(&vr.f) && MapListBox_Load(&vr.list_template) && MapInfoPane_Load(&vr.pane_template);
}

static void ViewReplay_Text(frameDef_t *frame, cstring_t text) {
    if (frame) UI_SetText(frame, "%s", text && text[0] ? text : " ");
}

/* The container's list or pane: the copy made on an earlier visit, else a new one from the template. */
static frameDef_t *ViewReplay_Child(frameDef_t *container, frameDef_t *template_root, cstring_t name) {
    frameDef_t *root = UI_FindChildFrame(container, name);
    if (!root && template_root) root = UI_CloneFrameTree(template_root, container);
    if (root) {
        UI_SetPoint(root, FRAMEPOINT_TOPLEFT, container, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
        UI_SetPoint(root, FRAMEPOINT_BOTTOMRIGHT, container, FRAMEPOINT_BOTTOMRIGHT, 0.0f, 0.0f);
    }
    return root;
}

/* A copy of the label NumPlayersLabel, or of its value, below `parent`; made once per loaded screen. */
static frameDef_t *ViewReplay_Copy(frameDef_t const *source, frameDef_t *parent, cstring_t name) {
    frameDef_t *copy = UI_FindChildFrame(parent, name);
    if (!copy && (copy = UI_CloneFrameTree(source, parent))) snprintf(copy->Name, sizeof(copy->Name), "%s", name);
    if (!copy) mi.Printf("ViewReplay: no copy of NumPlayersLabel for %s\n", name);
    return copy;
}

/* A row like NumPlayersLabel and NumPlayersValue, below the frame above. */
static void ViewReplay_AddRow(uint32_t i, frameDef_t *above) {
    char name[64];
    snprintf(name, sizeof(name), "ViewReplayRowLabel%u", i);
    vr.label[i] = ViewReplay_Copy(vr.f.NumPlayersLabel, vr.f.ViewReplayScreen, name);
    snprintf(name, sizeof(name), "ViewReplayRowValue%u", i);
    vr.value[i] = ViewReplay_Copy(vr.f.NumPlayersValue, vr.f.ViewReplayScreen, name);
    if (!vr.label[i] || !vr.value[i]) return;
    UI_SetPoint(vr.label[i], FRAMEPOINT_TOPLEFT, above, FRAMEPOINT_BOTTOMLEFT, 0.0f, -VR_ROW_GAP);
    UI_SetPoint(vr.value[i], FRAMEPOINT_TOPLEFT, vr.label[i], FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    ViewReplay_Text(vr.label[i], UI_GetString(vr_row_labels[i]));
}

/* The pop-up `made` below `parent`, titled with its entry `chosen`; made once per loaded screen. */
static frameDef_t *ViewReplay_PopUp(frameDef_t *parent, vrPopUp_t const *made, uint32_t chosen) {
    char name[64];
    snprintf(name, sizeof(name), "%sMenu", made->name);
    frameDef_t *popup = UI_FindChildFrame(parent, name), *menu;
    if (!popup && (popup = UI_ClonePopupMenu(parent, made->name, made->command)) && (menu = UI_PopupMenuOf(popup)))
        FOR_LOOP(i, made->count) UI_MenuAddItem(menu, UI_GetString(made->items[i].text), (int32_t)i);
    if (popup) UI_SetPopupTitle(popup, UI_GetString(made->items[chosen].text));
    return popup;
}

/* What Automatically Save Replays is set to; any other value than the pop-up's own saves by date, as retail does. */
static uint32_t ViewReplay_Saves(void) {
    uint32_t const value = (uint32_t)atoi(mi.Cvar_String("sv_replay_autosave", "0"));
    return value < vr_saves_popup.count ? value : 1;
}

/* The search box and the sort along the top of the list, which starts below them, and Automatically Save Replays
 * between the list and the panel's edge. */
static void ViewReplay_BuildFilter(frameDef_t *list) {
    frameDef_t *const files = vr.f.FileListFrame, *label;
    if (!(vr.search = UI_FindChildFrame(files, "ReplaySearchBox")) && (vr.search = MapFilter_SearchBox(files, "ReplaySearchBox")))
        snprintf(vr.search->Edit.Placeholder, sizeof(vr.search->Edit.Placeholder), "Search replays...");
    vr.sort = ViewReplay_PopUp(files, &vr_sort_popup, vr.view.sort);
    vr.saves = ViewReplay_PopUp(vr.f.GameSettingsPanel, &vr_saves_popup, ViewReplay_Saves());
    label = ViewReplay_Copy(vr.f.NumPlayersLabel, vr.f.GameSettingsPanel, "ViewReplaySavesLabel");
    if (!vr.search || !vr.sort || !vr.saves || !label) return; /* logged as it was made */
    UI_SetEditValue(vr.search, "");
    UI_SetSize(vr.search, files->Width - VR_SORT_WIDTH - 0.004f, VR_FILTER_HEIGHT);
    UI_SetPoint(vr.search, FRAMEPOINT_TOPLEFT, files, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    UI_SetSize(vr.sort, VR_SORT_WIDTH, VR_FILTER_HEIGHT - 0.004f);
    UI_SetPoint(vr.sort, FRAMEPOINT_TOPRIGHT, files, FRAMEPOINT_TOPRIGHT, 0.0f, -0.002f);
    if (list) UI_SetPoint(list, FRAMEPOINT_TOPLEFT, files, FRAMEPOINT_TOPLEFT, 0.0f, -VR_FILTER_HEIGHT - 0.004f);
    UI_SetSize(vr.saves, VR_SAVES_WIDTH, VR_FILTER_HEIGHT - 0.004f);
    UI_SetPoint(vr.saves, FRAMEPOINT_TOPRIGHT, files, FRAMEPOINT_BOTTOMRIGHT, 0.0f, -0.012f);
    UI_SetSize(label, files->Width - VR_SAVES_WIDTH - 0.008f, VR_FILTER_HEIGHT - 0.004f);
    UI_SetPoint(label, FRAMEPOINT_TOPLEFT, files, FRAMEPOINT_BOTTOMLEFT, 0.002f, -0.012f);
    label->Font.Justification.Vertical = FONT_JUSTIFYMIDDLE;
    UI_SetText(label, "%s:", UI_GetString("AUTOSAVE_REPLAY"));
}

/* Bind the loaded screen and give it its list, pane, rows and commands. M_Shutdown clears every frame when a replay
 * starts, so this runs on each visit and finds the copies of the same visit only. */
static bool ViewReplay_Build(void) {
    frameDef_t *root;
    if (!vr.f.ViewReplayScreen) return false;
    if ((root = ViewReplay_Child(vr.f.FileListFrame, vr.list_template.MapListBox, "MapListBox")) &&
        MapListBox_Bind(&vr.list_box, root)) {
        UI_BindMapList(root, &vr.list, NULL, VR_VISIBLE_ROWS, "menu_replay_select %u");
        FOR_LOOP(i, sizeof(vr_columns) / sizeof(*vr_columns)) root->MapListControl.Columns[i] = vr_columns[i];
        snprintf(root->MapListControl.ActivateCommand, sizeof(root->MapListControl.ActivateCommand),
                 "menu_replay_open");
    }
    ViewReplay_BuildFilter(root);
    vr.note = NULL;
    if ((root = ViewReplay_Child(vr.f.MapInfoPaneContainer, vr.pane_template.MapInfoPane, "MapInfoPane")) &&
        MapInfoPane_Bind(&vr.pane, root)) {
        UI_LayoutMapInfoPane(root);
        vr.note = UI_MapPreviewNote(&vr.pane, "ViewReplayNote");
    }
    FOR_LOOP(i, VR_NUM_ROWS) ViewReplay_AddRow(i, i ? vr.label[i - 1] : vr.f.NumPlayersLabel);
    vr.players = ViewReplay_Copy(vr.f.NumPlayersLabel, vr.f.ViewReplayScreen, "ViewReplayPlayers");
    if (vr.players && vr.label[VR_NUM_ROWS - 1]) {
        UI_SetSize(vr.players, vr.f.NumPlayersLabel->Width, VR_PLAYERS_HEIGHT);
        vr.players->Font.Justification.Vertical = FONT_JUSTIFYTOP; /* the lines start below the rows, as game_setup's */
        UI_SetPoint(vr.players, FRAMEPOINT_TOPLEFT, vr.label[VR_NUM_ROWS - 1], FRAMEPOINT_BOTTOMLEFT, 0.0f, -VR_ROW_GAP);
    }
    ViewReplay_Text(vr.f.OKButtonText, UI_GetString("KEY_VIEW_REPLAY")); /* the FDF's own texts */
    ViewReplay_Text(vr.f.CancelButtonText, UI_GetString("KEY_BACK"));
    UI_SetOnClick(vr.f.OKButton, "menu_replay_watch");
    UI_SetOnClick(vr.f.CancelButton, "menu_game");
    return true;
}

/* Every player of the replay on a line: name, race, team. */
static void ViewReplay_FormatPlayers(string_t out, uint32_t size) {
    uint32_t used = 0;
    out[0] = '\0';
    FOR_LOOP(i, MIN(vr.hdr.num_players, BZ_REPLAY_MAX_PLAYERS)) {
        replayPlayer_t const *pl = &vr.hdr.players[i];
        char team[64];
        int n;
        snprintf(team, sizeof(team), UI_GetString("TEAM_FORMAT"), (int)pl->team + 1); /* as the lobby's rows */
        n = snprintf(out + used, size - used, "%s%s, %s, %s", used ? "\n" : "", pl->name, ReplayList_Race(pl->race), team);
        if (n < 0 || (uint32_t)n >= size - used) break;
        used += (uint32_t)n;
    }
}

static uiMapListItem_t const *ViewReplay_Selected(void) {
    return vr.list.selected < vr.list.count ? &vr.list.items[vr.list.selected] : NULL;
}

/* The selected replay into the pane and the rows: its map as the custom game shows a map, then what was played. A
 * folder shows nothing, as in retail. */
static void ViewReplay_Show(void) {
    uiMapListItem_t const *sel = ViewReplay_Selected();
    uiMapListItem_t const *row = sel && sel->kind == UI_MAP_ITEM_MAP ? sel : NULL;
    cstring_t note = NULL;
    char text[4096], when[64] = "";
    PATHSTR preview = "";
    vr.readable = row && mi.ReadReplay(row->path, &vr.hdr);
    memset(&vr.map, 0, sizeof(vr.map));
    if (vr.readable) snprintf(vr.map.path, sizeof(vr.map.path), "%s", vr.hdr.map);
    if (vr.readable && !LAN_ParseMapInfo(&vr.map)) /* retail's words for a map not on this computer */
        note = UI_GetString("UNKNOWNMAP_DESCRIPTION");
    if (vr.readable && !vr.map.name[0]) snprintf(vr.map.name, sizeof(vr.map.name), "%s", vr.hdr.map_name);
    if (row && !vr.readable) /* another version, or not a replay: retail's title for a replay it cannot run */
        note = UI_GetString("REPLAY_CONFIRM");
    ViewReplay_Text(vr.note, note);
    if (vr.readable) UI_FindMapPreviewTexture(vr.hdr.map, preview, sizeof(preview));
    UI_ShowMapPreview(vr.pane.MinimapImage, preview);
    snprintf(text, sizeof(text), "%u", vr.map.players);
    ViewReplay_Text(vr.pane.MaxPlayersValue, vr.map.players ? text : NULL);
    if (vr.pane.MaxPlayersIcon) UI_SetHidden(vr.pane.MaxPlayersIcon, !vr.readable); /* retail: no icon without a map */
    ViewReplay_Text(vr.pane.MapNameValue, vr.map.name);
    UI_ShowMapInfoAuth(&vr.pane, vr.map.strongSigned);
    ViewReplay_Text(vr.pane.SuggestedPlayersValue, vr.map.suggestedPlayers);
    ViewReplay_Text(vr.pane.MapSizeValue, vr.map.mapSize);
    ViewReplay_Text(vr.pane.MapTilesetValue, vr.map.tileset);
    ViewReplay_Text(vr.pane.MapDescValue, vr.map.description);
    snprintf(text, sizeof(text), "%u", vr.hdr.num_players);
    ViewReplay_Text(vr.f.NumPlayersValue, vr.readable ? text : NULL);
    ReplayList_Length(vr.hdr.duration, text, sizeof(text));
    ViewReplay_Text(vr.value[VR_ROW_LENGTH], vr.readable ? text : NULL);
    /* localtime() has no answer for a date billions of years away, as a damaged file may hold; the game crashed on it. */
    time_t const date = (time_t)vr.hdr.date;
    struct tm const *const local = vr.readable ? localtime(&date) : NULL;
    if (local) strftime(when, sizeof(when), "%Y-%m-%d %H:%M", local);
    ViewReplay_Text(vr.value[VR_ROW_DATE], when);
    ViewReplay_FormatPlayers(text, sizeof(text));
    ViewReplay_Text(vr.players, vr.readable ? text : NULL);
    UI_SetEnabled(vr.f.OKButton, vr.readable);
}

/* The row of the file or folder `path`; UINT32_MAX without one. */
static uint32_t ViewReplay_Find(cstring_t path) {
    FOR_LOOP(i, path && *path ? vr.list.count : 0)
        if (vr.list.items[i].kind != UI_MAP_ITEM_NOTE && !strcmp(vr.list.items[i].path, path)) return i;
    return UINT32_MAX;
}

/* The list anew: the folder's files or what the search found, those on screen read at once. The row of `keep` is
 * selected, else the first, as retail selects its first row. */
static void ViewReplay_Fill(cstring_t keep) {
    ReplayList_Rows(&vr.view, &vr.list);
    vr.list.selected = vr.list.scroll = 0;
    if (ReplayList_Read(&vr.list, VR_VISIBLE_ROWS, VR_VISIBLE_ROWS)) ReplayList_Rows(&vr.view, &vr.list);
    uint32_t const kept = ViewReplay_Find(keep);
    vr.list.selected = kept != UINT32_MAX ? kept : UI_MapListStep(&vr.list, 0);
    UI_MapListReveal(&vr.list, VR_VISIBLE_ROWS);
    vr.list.visualScroll = (float)vr.list.scroll;
    ViewReplay_Show();
}

/* More headers were read, so a row may say more or stand elsewhere. The selection stays on its file, and the list only
 * moves for it when it was in view. */
static void ViewReplay_Update(void) {
    uiMapListItem_t const *item = ViewReplay_Selected();
    bool const seen = vr.list.selected >= vr.list.scroll && vr.list.selected < vr.list.scroll + VR_VISIBLE_ROWS;
    PATHSTR keep;
    snprintf(keep, sizeof(keep), "%s", item ? item->path : "");
    ReplayList_Rows(&vr.view, &vr.list);
    uint32_t const kept = ViewReplay_Find(keep);
    vr.list.selected = kept != UINT32_MAX ? kept : UI_MapListStep(&vr.list, MIN(vr.list.selected, vr.list.count - 1));
    if (seen) UI_MapListReveal(&vr.list, VR_VISIBLE_ROWS);
    if ((item = ViewReplay_Selected()) && strcmp(item->path, keep)) ViewReplay_Show();
}

/* Each visit starts in the replays folder, keeping the replay selected last time selected. */
static void ViewReplay_Init(void) {
    uiMapListItem_t const *item = ViewReplay_Selected();
    PATHSTR keep;
    memset(&vr.failed, 0, sizeof(vr.failed)); /* its frames went with the last visit's */
    if (!ViewReplay_Build()) return;
    snprintf(keep, sizeof(keep), "%s", item ? item->path : "");
    vr.view.dir[0] = vr.view.query[0] = '\0';
    ReplayList_Scan();
    ViewReplay_Fill(keep);
}

/* The search box's text, as typed. A search that is emptied opens the selected replay's folder, so the player sees where
 * the replay they found is, as the map lists do. */
static void ViewReplay_SetSearch(cstring_t text) {
    uiMapListItem_t const *item = ViewReplay_Selected();
    bool const was = MapSearch_Active(vr.view.query);
    PATHSTR keep;
    if (!strcmp(vr.view.query, text)) return;
    snprintf(vr.view.query, sizeof(vr.view.query), "%s", text);
    snprintf(keep, sizeof(keep), "%s", item ? item->path : "");
    if (was && !MapSearch_Active(text) && item && item->kind == UI_MAP_ITEM_MAP) {
        cstring_t const slash = strrchr(keep, '/');
        snprintf(vr.view.dir, sizeof(vr.view.dir), "%.*s", slash ? (int)(slash - keep) : 0, keep);
    }
    ViewReplay_Fill(keep);
}

static void ViewReplay_SetSort(uint32_t index) {
    uiMapListItem_t const *item = ViewReplay_Selected();
    PATHSTR keep;
    if (index >= vr_sort_popup.count) return;
    vr.view.sort = (replaySort_t)vr_sorts[index].value;
    UI_SetPopupTitle(vr.sort, vr_sorts[index].text);
    snprintf(keep, sizeof(keep), "%s", item ? item->path : "");
    ViewReplay_Fill(keep);
}

static void ViewReplay_SetSaves(uint32_t index) {
    char value[8];
    if (index >= vr_saves_popup.count) return;
    snprintf(value, sizeof(value), "%u", vr_saves[index].value);
    mi.Cvar_Set("sv_replay_autosave", value);
    UI_SetPopupTitle(vr.saves, UI_GetString(vr_saves[index].text));
}

/* The search follows its box and a few more headers are read each frame. The list glides to where the wheel or the keys
 * scrolled it, as the map browser's does. */
static void ViewReplay_Refresh(int msec) {
    if (vr.search) ViewReplay_SetSearch(UI_EditValue(vr.search));
    if (ReplayList_Read(&vr.list, VR_VISIBLE_ROWS, VR_HEADERS_A_FRAME)) ViewReplay_Update();
    float const target = (float)vr.list.scroll, diff = target - vr.list.visualScroll;
    vr.list.visualScroll = fabsf(diff) < 0.001f ? target : vr.list.visualScroll + diff * MIN((float)msec / 90.0f, 1.0f);
}

static void ViewReplay_Draw(void) {
    frameDef_t const *roots[] = { vr.f.ViewReplayScreen, vr.failed.modal };
    if (vr.f.ViewReplayScreen) UI_DrawFrames(roots, UI_DialogWar3Visible(&vr.failed) ? 2 : 1);
}

/* Why the replay did not open, in a box over the list; NULL closes it. */
void ViewReplay_ShowFailure(cstring_t text) {
    uiDialogWar3Init_t const init = { .modal_name = "ReplayFailedModal", .template_name = "DialogWar3" };
    uiDialogWar3Config_t const config = { .message = text, .icon = UI_DIALOG_WAR3_ICON_ERROR,
                                          .buttons = UI_DIALOG_WAR3_BUTTONS_OK, .ok_command = "menu_replay_failed" };
    if (!text) UI_DialogWar3Hide(&vr.failed);
    else if (UI_DialogWar3Init(&vr.failed, vr.f.ViewReplayScreen, &init)) UI_DialogWar3Show(&vr.failed, &config);
}

static void ViewReplay_Select(uint32_t index) {
    if (index >= vr.list.count) return;
    vr.list.selected = UI_MapListStep(&vr.list, index);
    UI_MapListReveal(&vr.list, VR_VISIBLE_ROWS);
    ViewReplay_Show();
}

/* Watch the selected replay: the client leaves the menu for it. */
static void ViewReplay_Watch(void) {
    char command[sizeof(vr.list.items[0].path) + 16];
    if (!vr.readable || !ViewReplay_Selected()) return;
    snprintf(command, sizeof(command), "replay \"%s\"\n", ViewReplay_Selected()->path);
    mi.Cmd_ExecuteText(command);
}

/* A double click or Return: a folder opens with "(up one level)" selected, "(up one level)" goes back with the
 * folder left selected, a replay is watched. */
static void ViewReplay_Open(void) {
    uiMapListItem_t const *item = ViewReplay_Selected();
    PATHSTR left;
    string_t slash;
    if (!item || item->kind == UI_MAP_ITEM_MAP) {
        ViewReplay_Watch();
        return;
    }
    if (item->kind == UI_MAP_ITEM_FOLDER) {
        snprintf(vr.view.dir, sizeof(vr.view.dir), "%s", item->path);
        ViewReplay_Fill(NULL);
    } else if (item->kind == UI_MAP_ITEM_PARENT) {
        snprintf(left, sizeof(left), "%s", vr.view.dir);
        if ((slash = strrchr(vr.view.dir, '/'))) *slash = '\0';
        else vr.view.dir[0] = '\0';
        ViewReplay_Fill(left);
    }
}

/* menu_replay_search [words]: search as if typed into the box (scripts and tests); no words go back to the folder. */
static void ViewReplay_Search_f(void) {
    char text[MAP_SEARCH_QUERY + 1];
    snprintf(text, sizeof(text), "%s", mi.Cmd_Argc() > 1 ? mi.Cmd_ArgsFrom(1) : "");
    if (vr.search) UI_SetEditValue(vr.search, text), ViewReplay_SetSearch(text);
}

static void ViewReplay_Select_f(void) { UI_MenuIndex(ViewReplay_Select); }
static void ViewReplay_Sort_f(void) { UI_MenuIndex(ViewReplay_SetSort); }
static void ViewReplay_Saves_f(void) { UI_MenuIndex(ViewReplay_SetSaves); }

/* The list's commands, registered once per process by UI_RegisterMenuCommands; menu_replay_ended is the client's
 * after a replay (CL_DisconnectMenu), which returns to retail's Single Player menu. */
void ViewReplay_RegisterCommands(void) {
    mi.Cmd_AddCommand("menu_replay_select", ViewReplay_Select_f);
    mi.Cmd_AddCommand("menu_replay_open", ViewReplay_Open);
    mi.Cmd_AddCommand("menu_replay_watch", ViewReplay_Watch);
    mi.Cmd_AddCommand("menu_replay_search", ViewReplay_Search_f);
    mi.Cmd_AddCommand("menu_replay_sort", ViewReplay_Sort_f);
    mi.Cmd_AddCommand("menu_replay_autosave", ViewReplay_Saves_f);
    mi.Cmd_AddCommand("menu_replay_ended", M_ShowSinglePlayerMenu);
    mi.Cmd_AddCommand("menu_replay_failed", ReplayFailed_f);
}

/* While the search box is typed in, Return leaves it, Escape empties it and then leaves it (as MapFilter_KeyEvent has
 * it); Up and Down move the list's selection all the same. A box over the list takes Return and Escape as its OK. */
static void ViewReplay_KeyEvent(int key, bool down) {
    bool const typing = vr.search && UI_EditHasFocus(vr.search);
    if (!down || !vr.f.ViewReplayScreen) return;
    if (UI_DialogWar3Visible(&vr.failed)) {
        if (key == VR_KEY_ENTER || key == VR_KEY_ESCAPE) ViewReplay_ShowFailure(NULL);
        return;
    }
    if (typing && key == VR_KEY_ESCAPE && UI_EditValue(vr.search)[0]) UI_SetEditValue(vr.search, "");
    else if (typing && (key == VR_KEY_ESCAPE || key == VR_KEY_ENTER)) UI_ClearEditFocus();
    else if (key == VR_KEY_ENTER) ViewReplay_Open();
    else if (key == VR_KEY_ESCAPE) mi.Cmd_ExecuteText("menu_game\n");
    else if (key == VR_KEY_UP && vr.list.selected > 0) ViewReplay_Select(vr.list.selected - 1);
    else if (key == VR_KEY_DOWN) ViewReplay_Select(vr.list.selected + 1);
}

uiScreen_t viewReplayScreen = {
    .name = "view-replay",
    .left = vr_left,
    /* LocalMultiplayerJoin.fdf anchors its list and map pane where ViewReplayScreen.fdf does; its pose frames them */
    .glue = { .panel = UI_GLUE_BATTLENET_CUSTOM },
    .load = ViewReplay_LoadScreen,
    .init = ViewReplay_Init,
    .refresh = ViewReplay_Refresh,
    .draw = ViewReplay_Draw,
    .key_event = ViewReplay_KeyEvent,
};
