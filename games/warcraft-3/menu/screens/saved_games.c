/*
 * saved_games.c - the Load Saved Game screen (docs/games/warcraft-3/save-load.md#frontend-load-saved-game-roc-and-tft).
 *
 * Retail 1.29.2's LoadSavedGameScreen.fdf: the saves in its file list and the selected save's map in the map info pane.
 * It was a bare list in the middle of the Single Player screen with English words (#3468). The list holds the same
 * basenames of the engine as the F10 menu's (hud/hud_menu.c), in the same order: the automatic saves first, then the
 * player's own, each newest first; the newest of all is selected as the screen opens. The client loads the save's map
 * later, never from a menu's draw or input callback.
 *
 * Below the list stand what 1.29.2 has no place for here: Delete, as on the game's own Save Game page, and how often a
 * solo game saves itself (#2968, docs/games/warcraft-3/automatic-saves.md). The list's last row tells of the saves that
 * another version of the game made, which were left out without a word before.
 */
#include <stdlib.h>
#include <strings.h>

#include "../menu_dialog.h"
#include "../menu_local.h"
#include "../menu_screen.h"
#include "../generated/load_saved_game_screen.h"
#include "../generated/map_info_pane.h"
#include "../generated/map_list_box.h"
#include "common/save_names.h"

#define SG_KEY_ENTER 13 // the Return key (client/keys.h)
#define SG_KEY_ESCAPE 27 // the Escape key
#define SG_KEY_UP 140 // client/keys.h K_UPARROW
#define SG_KEY_DOWN 141 // client/keys.h K_DOWNARROW
#define SG_NAMES_BYTES 16384 // bytes; the engine's NUL-delimited names of the saves
#define SG_ROW_GAP 0.012f // FDF units; from the list to the row below it, as View Replay's Automatically Save Replays
#define SG_ROW_HEIGHT 0.026f // FDF units; that row's pop-up, as there
#define SG_BUTTON_HEIGHT 0.031f // FDF units; a button's, as Maps Folder's
#define SG_DELETE_WIDTH 0.09f // FDF units; Delete, wide enough for the German "Löschen"
#define SG_AUTOSAVE_WIDTH 0.145f // FDF units; the pop-up fits "Every 15 minutes" beside its arrow

/* The screen's frames (retail's LoadSavedGameScreen, with a MapListBox and a MapInfoPane in its containers) and the
 * save shown. */
typedef struct {
    LoadSavedGameScreen_t f;
    MapListBox_t list_template, list_box;
    MapInfoPane_t pane_template, pane;
    frameDef_t *remove, *autosave; /* Delete, and the pop-up of how often a solo game saves itself */
    uiMapListState_t list;
    uiMapListItem_t map;           /* the selected save's map, as the map pane shows it */
    uiDialogWar3_t ask;            /* the question before a save is deleted */
} savedGames_t;

static cstring_t const sg_left[] = { "GameSettingsPanel", NULL };
/* What the pop-up offers: minutes of play between two automatic saves, 0 for none (sv_autosave). */
static uint32_t const sg_minutes[] = { 0, 5, 10, 15 };

static savedGames_t sg;

/* A name that can be a file's in the saves folder on every platform, and a word of a command. */
bool SavedGames_NameSafe(cstring_t name) {
    size_t len;

    if (!name || !(len = strlen(name)) || len >= CMDARG_LEN ||
        !strcmp(name, ".") || !strcmp(name, "..") || name[len - 1] == '.') return false;
    for (cstring_t p = name; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 0x20 || strchr("\\/:*?\"<>|", ch)) return false;
    }
    return true;
}

static bool SavedGames_LoadScreen(void) {
    return UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf") &&
           UI_EnsureFDF("UI\\FrameDef\\Glue\\StandardTemplates.fdf") &&
           UI_EnsureFDF("UI\\FrameDef\\Glue\\OptionsMenu.fdf") && /* the pop-up clones its ModelDetailMenu */
           LoadSavedGameScreen_Load(&sg.f) && MapListBox_Load(&sg.list_template) && MapInfoPane_Load(&sg.pane_template);
}

static cstring_t SavedGames_MinutesText(uint32_t minutes) {
    static char text[32];
    if (!minutes) return UI_GetString("OFF"); /* the game's own word (GlobalStrings) */
    snprintf(text, sizeof(text), minutes == 1 ? "Every minute" : "Every %u minutes", minutes);
    return text;
}

/* Delete, and how often a solo game saves itself, in a row below the list of what that makes. The pop-up stands here and
 * not in Options, as Automatically Save Replays stands in View Replay too (docs/design/guidelines/additions-are-opt-out.md).
 * Made once per loaded screen. */
static void SavedGames_BuildRow(void) {
    frameDef_t *const files = sg.f.FileListFrame, *const panel = sg.f.GameSettingsPanel;
    frameDef_t *label = UI_FindChildFrame(panel, "SavedGamesAutosaveLabel"), *menu;

    if (!(sg.remove = UI_FindChildFrame(panel, "SavedGamesDelete")))
        sg.remove = UI_CloneButton(panel, &(uiButtonCopy_t){ "SavedGamesDelete", "KEY_DELETE", "menu_single_player_save_delete_confirm" });
    if (!(sg.autosave = UI_FindChildFrame(panel, "SavedGamesAutosaveMenu")) &&
        (sg.autosave = UI_ClonePopupMenu(panel, "SavedGamesAutosave", "menu_autosave")) && (menu = UI_PopupMenuOf(sg.autosave)))
        FOR_LOOP(i, sizeof(sg_minutes) / sizeof(*sg_minutes))
            UI_MenuAddItem(menu, SavedGames_MinutesText(sg_minutes[i]), (int32_t)sg_minutes[i]);
    if (!label && (label = UI_CloneFrameTree(UI_FindFrame("StandardLabelTextTemplate"), panel)))
        snprintf(label->Name, sizeof(label->Name), "SavedGamesAutosaveLabel");
    if (!sg.remove || !sg.autosave || !label) return; /* logged as it was made */
    UI_SetSize(sg.remove, SG_DELETE_WIDTH, SG_BUTTON_HEIGHT);
    UI_SetPoint(sg.remove, FRAMEPOINT_LEFT, files, FRAMEPOINT_BOTTOMLEFT, 0.0f, -SG_ROW_GAP - SG_ROW_HEIGHT / 2.0f);
    UI_SetSize(sg.autosave, SG_AUTOSAVE_WIDTH, SG_ROW_HEIGHT);
    UI_SetPoint(sg.autosave, FRAMEPOINT_TOPRIGHT, files, FRAMEPOINT_BOTTOMRIGHT, 0.0f, -SG_ROW_GAP);
    UI_SetSize(label, files->Width - SG_DELETE_WIDTH - SG_AUTOSAVE_WIDTH - 0.008f, SG_ROW_HEIGHT);
    UI_SetPoint(label, FRAMEPOINT_TOPRIGHT, sg.autosave, FRAMEPOINT_TOPLEFT, -0.004f, 0.0f);
    label->Font.Justification.Horizontal = FONT_JUSTIFYRIGHT;
    label->Font.Justification.Vertical = FONT_JUSTIFYMIDDLE;
    UI_SetText(label, "Save automatically:");
    UI_SetPopupTitle(sg.autosave, SavedGames_MinutesText((uint32_t)atoi(mi.Cvar_String("sv_autosave", "0"))));
}

/* Bind the loaded screen and give it its list, pane and commands. M_Shutdown clears every frame when a game starts, so this
 * runs on each visit and finds the copies of the same visit only. */
static bool SavedGames_Build(void) {
    frameDef_t *root;
    if (!sg.f.LoadSavedGameScreen) return false;
    if ((root = UI_FillContainer(sg.f.FileListFrame, sg.list_template.MapListBox)) && MapListBox_Bind(&sg.list_box, root)) {
        UI_BindMapList(root, &sg.list, NULL, UI_FILE_LIST_ROWS, "menu_single_player_save_select %u");
        UI_SetFileListRows(root);
        /* Match 1.29.2 LoadSavedGameScreen (0x558b4b): double-clicking a save loads it like OKButton. */
        snprintf(root->MapListControl.ActivateCommand, sizeof(root->MapListControl.ActivateCommand), "menu_single_player_save_load");
    }
    if ((root = UI_FillContainer(sg.f.MapInfoPaneContainer, sg.pane_template.MapInfoPane)) && MapInfoPane_Bind(&sg.pane, root))
        UI_LayoutMapInfoPane(root);
    SavedGames_BuildRow();
    UI_SetOnClick(sg.f.OKButton, "menu_single_player_save_load");
    UI_SetOnClick(sg.f.CancelButton, "menu_game");
    return true;
}

/* The screen takes the list's commands: it shows, as the console reaches them from any other too, and nothing is asked. */
static bool SavedGames_Ready(void) { return UI_GetCurrentScreen() == &savedGamesScreen && !UI_DialogWar3Visible(&sg.ask); }

/* The selected save; NULL while a note is all the list has. */
static uiMapListItem_t const *SavedGames_Selected(void) {
    uiMapListItem_t const *item = sg.list.selected < sg.list.count ? &sg.list.items[sg.list.selected] : NULL;
    return item && item->kind == UI_MAP_ITEM_FILE ? item : NULL;
}

/* Both spellings of the folders of the Frozen Throne's campaigns, classic and Reforged. Reign of Chaos mounts neither. */
static bool SavedGames_FrozenThroneMap(cstring_t map) {
    static cstring_t const folders[] = { "Maps\\FrozenThrone\\Campaign\\", "Maps/FrozenThrone/Campaign/",
                                         "Campaign\\Reforged\\TFT\\", "Campaign/Reforged/TFT/" };
    FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) if (!strncasecmp(map, folders[i], strlen(folders[i]))) return true;
    return false;
}

/* A save of a Frozen Throne campaign turns the expansion on before it is loaded. */
bool SinglePlayerMenu_PrepareSavedGameMap(cstring_t map) {
    if (!SavedGames_FrozenThroneMap(map)) return false;
    mi.Cvar_Set("fs_expansion", "1");
    return true;
}

/* The selected save's map into the pane, as the custom game shows a map. For a map that is not on this computer it has its
 * file's name and retail's words for that; one of the Frozen Throne seen from Reign of Chaos is only not mounted yet. */
static void SavedGames_Show(void) {
    uiMapListItem_t const *save = SavedGames_Selected();
    memset(&sg.map, 0, sizeof(sg.map));
    if (save && mi.GetSaveMap(save->path, sg.map.path, sizeof(sg.map.path)) && !LAN_ParseMapInfo(&sg.map)) {
        UI_DefaultMapName(sg.map.path, sg.map.name, sizeof(sg.map.name));
        if (!SavedGames_FrozenThroneMap(sg.map.path))
            snprintf(sg.map.description, sizeof(sg.map.description), "%s", UI_GetString("UNKNOWNMAP_DESCRIPTION"));
    }
    UI_ShowPaneMap(&sg.pane, &sg.map);
    UI_SetEnabled(sg.f.OKButton, save != NULL);
    if (sg.remove) UI_SetEnabled(sg.remove, save != NULL);
}

static void SavedGames_Select(uint32_t index) {
    if (index >= sg.list.count || !SavedGames_Ready()) return;
    sg.list.selected = UI_MapListStep(&sg.list, index);
    UI_MapListReveal(&sg.list, UI_FILE_LIST_ROWS);
    SavedGames_Show();
}

/* The row of the save `name`, or `otherwise` when the list has none. The note's row has no name and is none. */
static uint32_t SavedGames_Row(cstring_t name, uint32_t otherwise) {
    FOR_LOOP(i, sg.list.count)
        if (sg.list.items[i].kind == UI_MAP_ITEM_FILE && !strcmp(sg.list.items[i].path, name)) return i;
    return otherwise;
}

/* Lists the automatic saves among `names`, or the player's own. `newest` becomes the first of all the listed names, which
 * come newest first. Returns how many another version of the game made; a damaged file is not counted. */
static uint32_t SavedGames_Add(cstring_t names, bool automatic, cstring_t *newest) {
    uint32_t foreign = 0;

    for (cstring_t name = names; *name; name += strlen(name) + 1) {
        PATHSTR map;
        uiMapListItem_t *item = sg.list.items + sg.list.count;

        if (WC3_SaveIsAutomatic(name) != automatic || !SavedGames_NameSafe(name)) continue;
        if (sg.list.count >= UI_MAX_MAP_LIST_ITEMS - 1) continue; /* the last row is the note's */
        if (!mi.GetSaveMap(name, map, sizeof(map))) {
            foreign += mi.SaveIsForeign(name);
            continue;
        }
        snprintf(item->path, sizeof(item->path), "%s", name);
        WC3_SaveLabel(item->name, sizeof(item->name), name);
        item->kind = UI_MAP_ITEM_FILE;
        if (!*newest || name < *newest) *newest = name;
        sg.list.count++;
    }
    return foreign;
}

/* The list's last row: why it is empty, or how many saves it leaves out. */
static void SavedGames_AddNote(uint32_t foreign) {
    uiMapListItem_t *item = sg.list.items + sg.list.count;
    if (!foreign && sg.list.count) return;
    item->kind = UI_MAP_ITEM_NOTE;
    if (!foreign) snprintf(item->name, sizeof(item->name), "No saved games available.");
    else if (foreign == 1) snprintf(item->name, sizeof(item->name), "1 save of another version cannot be loaded.");
    else snprintf(item->name, sizeof(item->name), "%u saves of another version cannot be loaded.", foreign);
    sg.list.count++;
}

/* Reads the folder again. The selected save stays so while it is there, else the newest one is. */
static void SavedGames_Fill(void) {
    static char names[SG_NAMES_BYTES];
    uiMapListItem_t const *save = SavedGames_Selected();
    uint32_t const generation = sg.list.generation + 1;
    cstring_t newest = NULL;
    uint32_t foreign;
    PATHSTR kept;

    snprintf(kept, sizeof(kept), "%s", save ? save->path : "");
    memset(&sg.list, 0, sizeof(sg.list));
    sg.list.generation = generation;
    memset(names, 0, sizeof(names));
    mi.ListSaves(names, sizeof(names));
    foreign = SavedGames_Add(names, true, &newest);
    foreign += SavedGames_Add(names, false, &newest);
    SavedGames_AddNote(foreign);
    sg.list.selected = SavedGames_Row(kept, SavedGames_Row(newest ? newest : "", 0));
    UI_MapListReveal(&sg.list, UI_FILE_LIST_ROWS);
    sg.list.visualScroll = (float)sg.list.scroll;
    SavedGames_Show();
}

/* Each visit begins at the newest save. */
static void SavedGames_Init(void) {
    memset(&sg.ask, 0, sizeof(sg.ask)); /* its frames went with the last visit's */
    sg.list.count = 0;
    if (SavedGames_Build()) SavedGames_Fill();
}

static void SavedGames_Refresh(int msec) { UI_MapListGlide(&sg.list, msec); }

static void SavedGames_Draw(void) {
    frameDef_t const *roots[] = { sg.f.LoadSavedGameScreen, sg.ask.modal };
    if (sg.f.LoadSavedGameScreen) UI_DrawFrames(roots, UI_DialogWar3Visible(&sg.ask) ? 2 : 1);
}

static void SavedGames_Load(void) {
    uiMapListItem_t const *save = SavedGames_Selected();
    PATHSTR map;

    if (!save || !SavedGames_Ready()) return;
    /* A slot may have been removed or replaced while the chooser is open. */
    if (!mi.GetSaveMap(save->path, map, sizeof(map))) {
        SavedGames_Fill();
        return;
    }
    SinglePlayerMenu_PrepareSavedGameMap(map);
    mi.LoadSavedGame(save->path);
}

static void SavedGames_AskDelete(void) {
    uiMapListItem_t const *save = SavedGames_Selected();
    uiDialogWar3Init_t const init = { .modal_name = "SavedGameDeleteModal", .template_name = "DialogWar3" };
    if (save && SavedGames_Ready() && UI_DialogWar3Init(&sg.ask, sg.f.LoadSavedGameScreen, &init))
        UI_DialogWar3Ask(&sg.ask, &(uiDialogWar3Question_t){ .key = "DELETE_MESSAGE", .name = save->name,
            .yes_command = "menu_single_player_save_delete", .no_command = "menu_single_player_save_keep" });
}

static void SavedGames_Delete(void) {
    uiMapListItem_t const *save = SavedGames_Selected();
    if (!save || UI_GetCurrentScreen() != &savedGamesScreen || !UI_DialogWar3Visible(&sg.ask)) return;
    UI_DialogWar3Hide(&sg.ask);
    if (mi.DeleteSave(save->path)) SavedGames_Fill();
}

static void SavedGames_Keep(void) { UI_DialogWar3Hide(&sg.ask); }

static void SavedGames_SetAutosave(uint32_t minutes) {
    char value[16];
    snprintf(value, sizeof(value), "%u", minutes);
    mi.Cvar_Set("sv_autosave", value);
    UI_SetPopupTitle(sg.autosave, SavedGames_MinutesText(minutes));
}

static void SavedGames_Open_f(void) { UI_RequestScreen(&savedGamesScreen, savedGamesScreen.glue, NULL); }
static void SavedGames_Select_f(void) { UI_MenuIndex(SavedGames_Select); }
static void SavedGames_Autosave_f(void) { UI_MenuIndex(SavedGames_SetAutosave); }

/* Registered once per process by UI_RegisterMenuCommands. */
void SavedGames_RegisterCommands(void) {
    mi.Cmd_AddCommand("menu_single_player_saved_games", SavedGames_Open_f);
    mi.Cmd_AddCommand("menu_single_player_save_select", SavedGames_Select_f);
    mi.Cmd_AddCommand("menu_single_player_save_load", SavedGames_Load);
    mi.Cmd_AddCommand("menu_single_player_save_delete_confirm", SavedGames_AskDelete);
    mi.Cmd_AddCommand("menu_single_player_save_delete", SavedGames_Delete);
    mi.Cmd_AddCommand("menu_single_player_save_keep", SavedGames_Keep);
    mi.Cmd_AddCommand("menu_autosave", SavedGames_Autosave_f);
}

/* Escape answers the question with No, then leaves the screen: one step back each, as the buttons do. */
static void SavedGames_KeyEvent(int key, bool down) {
    if (!down || !sg.f.LoadSavedGameScreen) return;
    if (UI_DialogWar3Visible(&sg.ask)) {
        if (key == SG_KEY_ESCAPE) SavedGames_Keep();
        return;
    }
    if (key == SG_KEY_ENTER) SavedGames_Load();
    else if (key == SG_KEY_ESCAPE) mi.Cmd_ExecuteText("menu_game\n");
    else if (key == SG_KEY_UP && sg.list.selected > 0) SavedGames_Select(sg.list.selected - 1);
    else if (key == SG_KEY_DOWN) SavedGames_Select(sg.list.selected + 1);
}

uiScreen_t savedGamesScreen = {
    .name = "saved-games",
    .left = sg_left,
    /* LoadSavedGameScreen.fdf anchors its list and map pane where LocalMultiplayerJoin.fdf does; its pose frames them */
    .glue = { .panel = UI_GLUE_BATTLENET_CUSTOM },
    .load = SavedGames_LoadScreen,
    .init = SavedGames_Init,
    .refresh = SavedGames_Refresh,
    .draw = SavedGames_Draw,
    .key_event = SavedGames_KeyEvent,
};
