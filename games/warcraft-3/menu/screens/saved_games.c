/* saved_games.c - the Load Saved Game panel of the Single Player screen: the saves this game can load, a pop-up for how
 * often a solo game saves itself (#2968, docs/games/warcraft-3/automatic-saves.md) and a line about the saves that
 * another version of the game made, which were left out without a word before.
 *
 * It lists the same basenames of the engine in the same order as the F10 menu does (hud/hud_menu.c): the automatic saves
 * first, then the player's own, each newest first. The newest of all is selected as the panel opens. The client loads
 * the save's map later, never from a menu's draw or input callback. */
#include "saved_games.h"
#include "../menu_screen.h"
#include "../generated/map_list_box.h"
#include "common/save_names.h"

#include <stdlib.h>

#define SAVED_GAMES_ENUM_BYTES 16384 // bytes; bounded engine save-basename enumeration
#define SAVED_GAMES_ROWS 12 // rows; list height 0.24 / 0.019 with FDF insets
#define SAVED_GAMES_POPUP_WIDTH 0.145f // FDF units; fits "Every 15 minutes" beside the pop-up's arrow
#define SAVED_GAMES_ROW_HEIGHT 0.026f // FDF units; the pop-up's row, as View Replay's Automatically Save Replays

/* What the pop-up offers: minutes of play between two automatic saves, 0 for none (sv_autosave). */
static uint32_t const saved_games_minutes[] = { 0, 5, 10, 15 };

/* The panel's frames, made once for each loaded screen, and what its list shows. */
static struct {
    frameDef_t *panel, *title, *list, *empty, *note, *popup;
    frameDef_t *load, *remove; /* the buttons that need a selected save */
    MapListBox_t art;
    uiMapListState_t saves;
    uiDialogWar3_t *dialog;
} saved_games;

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

bool SavedGames_Made(void) { return saved_games.panel != NULL; }

/* The panel takes commands and keys: it shows, and nothing is asked. */
static bool SavedGames_Active(void) {
    return UI_GetCurrentScreen() == &singlePlayerMenuScreen && saved_games.panel && !saved_games.panel->hidden;
}

static void SavedGames_UpdateButtons(void) {
    bool selected = saved_games.saves.selected < saved_games.saves.count && mi.GetSaveMap && mi.LoadSavedGame;
    if (saved_games.load) UI_SetEnabled(saved_games.load, selected);
    if (saved_games.remove) UI_SetEnabled(saved_games.remove, selected && mi.DeleteSave && saved_games.dialog->frame);
    if (saved_games.empty) UI_SetHidden(saved_games.empty, saved_games.saves.count != 0);
}

static void SavedGames_Select(uint32_t index) {
    uiMapListState_t *saves = &saved_games.saves;
    if (index >= saves->count) return;
    saves->selected = index;
    if (index < saves->scroll) saves->scroll = index;
    if (index >= saves->scroll + SAVED_GAMES_ROWS) saves->scroll = index - SAVED_GAMES_ROWS + 1;
    saves->visualScroll = (float)saves->scroll;
}

/* The row of the save `name`, or `otherwise` when the list has none. */
static uint32_t SavedGames_Row(cstring_t name, uint32_t otherwise) {
    FOR_LOOP(i, saved_games.saves.count) if (!strcmp(saved_games.saves.items[i].path, name)) return i;
    return otherwise;
}

/* Lists the automatic saves among `names`, or the player's own. `newest` becomes the first of all the listed names, which
 * come newest first. Returns how many another version of the game made; a damaged file is not counted. */
static uint32_t SavedGames_Add(cstring_t names, bool automatic, cstring_t *newest) {
    uiMapListState_t *saves = &saved_games.saves;
    uint32_t foreign = 0;

    for (cstring_t name = names; *name; name += strlen(name) + 1) {
        PATHSTR map;
        uiMapListItem_t *item = saves->items + saves->count;

        if (WC3_SaveIsAutomatic(name) != automatic || !SavedGames_NameSafe(name)) continue;
        if (saves->count >= UI_MAX_MAP_LIST_ITEMS || strlen(name) >= sizeof(item->path)) continue;
        if (!mi.GetSaveMap(name, map, sizeof(map))) {
            foreign += mi.SaveIsForeign(name);
            continue;
        }
        snprintf(item->path, sizeof(item->path), "%s", name);
        WC3_SaveLabel(item->name, sizeof(item->name), name);
        if (!*newest || name < *newest) *newest = name;
        saves->count++;
    }
    return foreign;
}

/* Reads the folder again. The selected save stays so while it is there, else the newest one is. */
static void SavedGames_Refresh(void) {
    uiMapListState_t *saves = &saved_games.saves;
    char names[SAVED_GAMES_ENUM_BYTES] = { 0 }, kept[sizeof(saves->items[0].path)] = { 0 };
    uint32_t const generation = saves->generation + 1;
    uint32_t foreign = 0;
    cstring_t newest = NULL;

    if (saves->selected < saves->count) snprintf(kept, sizeof(kept), "%s", saves->items[saves->selected].path);
    memset(saves, 0, sizeof(*saves));
    saves->generation = generation;
    if (mi.ListSaves && mi.GetSaveMap) {
        mi.ListSaves(names, sizeof(names));
        foreign = SavedGames_Add(names, true, &newest);
        foreign += SavedGames_Add(names, false, &newest);
    }
    SavedGames_Select(SavedGames_Row(kept, SavedGames_Row(newest ? newest : "", 0)));
    if (saved_games.note) {
        UI_SetHidden(saved_games.note, !foreign);
        if (foreign == 1) UI_SetText(saved_games.note, "One save was made with another version of the game and cannot be loaded.");
        else UI_SetText(saved_games.note, "%u saves were made with another version of the game and cannot be loaded.", foreign);
    }
    SavedGames_UpdateButtons();
}

/* A copy of the template `source` below the panel. */
static frameDef_t *SavedGames_Text(cstring_t source, cstring_t name, float width, float height, float x, float y) {
    frameDef_t *text = UI_CloneFrameTree(UI_FindFrame(source), saved_games.panel);
    if (!text) return NULL;
    snprintf(text->Name, sizeof(text->Name), "%s", name);
    UI_SetSize(text, width, height);
    UI_SetPoint(text, FRAMEPOINT_TOPLEFT, saved_games.panel, FRAMEPOINT_TOPLEFT, x, y);
    return text;
}

/* A copy of the main panel's Load Saved Game button. */
static void SavedGames_Button(frameDef_t const *source, cstring_t name, cstring_t title, float x, cstring_t command) {
    frameDef_t *outer = source ? UI_CloneFrameTree(source, saved_games.panel) : NULL, *button, *label;

    if (!outer) return;
    snprintf(outer->Name, sizeof(outer->Name), "%s", name);
    /* Clones retain the authored LoadSavedBackdrop's opposing anchors. Clear
     * them so our explicit button width and left position control the rect. */
    outer->AnyPointsSet = false;
    UI_SetSize(outer, 0.123f, 0.034f);
    UI_SetPoint(outer, FRAMEPOINT_TOPLEFT, saved_games.panel, FRAMEPOINT_TOPLEFT, x, -0.388f);
    button = UI_FindChildFrame(outer, "LoadSavedButton");
    label = button ? UI_FindChildFrame(button, "LoadSavedButtonText") : NULL;
    if (!button || !label) return;
    button->AnyPointsSet = false;
    UI_SetPoint(button, FRAMEPOINT_TOPLEFT, outer, FRAMEPOINT_TOPLEFT, 0, 0);
    UI_SetPoint(button, FRAMEPOINT_BOTTOMRIGHT, outer, FRAMEPOINT_BOTTOMRIGHT, 0, 0);
    UI_SetText(label, "%s", title);
    UI_SetOnClick(button, "%s", command);
}

static cstring_t SavedGames_MinutesText(uint32_t minutes) {
    static char text[32];
    if (!minutes) return UI_GetString("OFF"); /* the game's own word (GlobalStrings) */
    snprintf(text, sizeof(text), minutes == 1 ? "Every minute" : "Every %u minutes", minutes);
    return text;
}

/* How often a solo game saves itself, below the list of what that makes. It stands here and not in Options, as
 * Automatically Save Replays stands in View Replay too (docs/design/guidelines/additions-are-opt-out.md). */
static void SavedGames_PopUp(void) {
    frameDef_t *label, *menu;

    UI_EnsureFDF("UI\\FrameDef\\Glue\\OptionsMenu.fdf"); /* the pop-up is a copy of its ModelDetailMenu */
    label = SavedGames_Text("StandardLabelTextTemplate", "SavedGamesAutosaveLabel", 0.2f, SAVED_GAMES_ROW_HEIGHT, 0.004f, -0.352f);
    if (label) label->Font.Justification.Vertical = FONT_JUSTIFYMIDDLE, UI_SetText(label, "Save automatically:");
    if (!(saved_games.popup = UI_ClonePopupMenu(saved_games.panel, "SavedGamesAutosave", "menu_autosave"))) return;
    UI_SetSize(saved_games.popup, SAVED_GAMES_POPUP_WIDTH, SAVED_GAMES_ROW_HEIGHT);
    UI_SetPoint(saved_games.popup, FRAMEPOINT_TOPRIGHT, saved_games.panel, FRAMEPOINT_TOPLEFT, 0.41f, -0.352f);
    if ((menu = UI_PopupMenuOf(saved_games.popup)))
        FOR_LOOP(i, sizeof(saved_games_minutes) / sizeof(*saved_games_minutes))
            UI_MenuAddItem(menu, SavedGames_MinutesText(saved_games_minutes[i]), (int32_t)saved_games_minutes[i]);
}

/* The authored MapListBox shows the saves. */
static void SavedGames_List(void) {
    MapListBox_t source = { 0 };

    if (!MapListBox_Load(&source) || !(saved_games.list = UI_CloneFrameTree(source.MapListBox, saved_games.panel))) return;
    MapListBox_Bind(&saved_games.art, saved_games.list);
    snprintf(saved_games.list->Name, sizeof(saved_games.list->Name), "SavedGamesList");
    UI_SetSize(saved_games.list, 0.41f, 0.275f);
    UI_SetPoint(saved_games.list, FRAMEPOINT_TOPLEFT, saved_games.panel, FRAMEPOINT_TOPLEFT, 0.0f, -0.05f);
    /* Cloning changes the root name, so re-anchor the scrollbar to the clone. */
    if (saved_games.art.MapListScrollBar)
        UI_SetPoint(saved_games.art.MapListScrollBar, FRAMEPOINT_TOPRIGHT, saved_games.list, FRAMEPOINT_TOPRIGHT, 0, 0);
}

static void SavedGames_Build(frameDef_t *menu, frameDef_t const *button) {
    if (!(saved_games.panel = UI_Spawn(FT_FRAME, menu))) return;
    snprintf(saved_games.panel->Name, sizeof(saved_games.panel->Name), "SavedGamesPanel");
    UI_SetSize(saved_games.panel, 0.42f, 0.425f);
    UI_SetPoint(saved_games.panel, FRAMEPOINT_CENTER, menu, FRAMEPOINT_CENTER, -0.12f, -0.0175f);
    saved_games.title = SavedGames_Text("StandardTitleTextTemplate", "SavedGamesTitle", 0.37f, 0.035f, 0.02f, -0.005f);
    if (saved_games.title) UI_SetText(saved_games.title, "Load Saved Game");
    saved_games.empty = SavedGames_Text("StandardSmallTextTemplate", "SavedGamesEmpty", 0.37f, 0.028f, 0.03f, -0.08f);
    if (saved_games.empty) UI_SetText(saved_games.empty, "No saved games available.");
    SavedGames_List();
    saved_games.note = SavedGames_Text("StandardSmallTextTemplate", "SavedGamesNote", 0.40f, 0.02f, 0.004f, -0.328f);
    SavedGames_PopUp();
    SavedGames_Button(button, "SavedGamesLoad", "Load", 0.03f, "menu_single_player_save_load");
    SavedGames_Button(button, "SavedGamesDelete", "Delete", 0.165f, "menu_single_player_save_delete_confirm");
    SavedGames_Button(button, "SavedGamesBack", "Back", 0.30f, "menu_game");
}

/* The button inside the copy of LoadSavedBackdrop `name`. */
static frameDef_t *SavedGames_FindButton(cstring_t name) {
    frameDef_t *outer = UI_FindChildFrame(saved_games.panel, name);
    return outer ? UI_FindChildFrame(outer, "LoadSavedButton") : NULL;
}

/* FDF clones survive panel navigation. Rebind, rather than allocating more controls, when the screen is initialised again
 * on an existing tree. */
void SavedGames_Create(frameDef_t *menu, frameDef_t const *button, uiDialogWar3_t *dialog) {
    saved_games.dialog = dialog;
    saved_games.list = NULL;
    saved_games.panel = menu ? UI_FindChildFrame(menu, "SavedGamesPanel") : NULL;
    if (!saved_games.panel) SavedGames_Build(menu, button);
    if (!saved_games.panel) return;
    saved_games.title = UI_FindChildFrame(saved_games.panel, "SavedGamesTitle");
    saved_games.list = UI_FindChildFrame(saved_games.panel, "SavedGamesList");
    saved_games.empty = UI_FindChildFrame(saved_games.panel, "SavedGamesEmpty");
    saved_games.note = UI_FindChildFrame(saved_games.panel, "SavedGamesNote");
    saved_games.popup = UI_FindChildFrame(saved_games.panel, "SavedGamesAutosaveMenu");
    saved_games.load = SavedGames_FindButton("SavedGamesLoad");
    saved_games.remove = SavedGames_FindButton("SavedGamesDelete");
    if (saved_games.list) {
        UI_BindMapList(saved_games.list, &saved_games.saves, saved_games.title, SAVED_GAMES_ROWS, "menu_single_player_save_select %u");
        /* Match 1.29.2 LoadSavedGameScreen (0x558b4b): double-clicking a save loads it like OKButton. */
        snprintf(saved_games.list->MapListControl.ActivateCommand,
                 sizeof(saved_games.list->MapListControl.ActivateCommand), "menu_single_player_save_load");
    }
    SavedGames_UpdateButtons();
}

void SavedGames_Show(bool show) {
    if (!saved_games.panel) return;
    if (show && saved_games.panel->hidden) saved_games.saves.count = 0; /* a new visit begins at the newest save */
    UI_SetHidden(saved_games.panel, !show);
    if (!show) return;
    UI_SetPopupTitle(saved_games.popup, SavedGames_MinutesText((uint32_t)atoi(mi.Cvar_String("sv_autosave", "0"))));
    SavedGames_Refresh();
}

bool SavedGames_Scroll(float fdf_x, float fdf_y, int delta) {
    if (!SavedGames_Active() || !saved_games.list || !delta || !UI_FrameContainsPoint(saved_games.list, fdf_x, fdf_y)) return false;
    UI_MapListScroll(saved_games.list, delta > 0);
    saved_games.saves.visualScroll = (float)saved_games.saves.scroll;
    return true;
}

void SavedGames_Key(int key) {
    if (key == 13) SinglePlayerMenu_LoadSelectedSave();
    else if (key == 27) mi.Cmd_ExecuteText("menu_game\n");
    else if (key == 140 && saved_games.saves.selected > 0) SinglePlayerMenu_SelectSavedGame(saved_games.saves.selected - 1);
    else if (key == 141) SinglePlayerMenu_SelectSavedGame(saved_games.saves.selected + 1);
}

void SinglePlayerMenu_SetAutosave(uint32_t minutes) {
    char value[16];
    snprintf(value, sizeof(value), "%u", minutes);
    mi.Cvar_Set("sv_autosave", value);
    UI_SetPopupTitle(saved_games.popup, SavedGames_MinutesText(minutes));
}

void SinglePlayerMenu_SelectSavedGame(uint32_t index) {
    if (!SavedGames_Active() || UI_DialogWar3Visible(saved_games.dialog)) return;
    SavedGames_Select(index);
    SavedGames_UpdateButtons();
}

bool SinglePlayerMenu_PrepareSavedGameMap(cstring_t map) {
    static cstring_t const backslash_prefix = "Maps\\FrozenThrone\\Campaign\\";
    static cstring_t const slash_prefix = "Maps/FrozenThrone/Campaign/";
    bool const is_tft_campaign = map &&
        (!strncasecmp(map, backslash_prefix, strlen(backslash_prefix)) ||
         !strncasecmp(map, slash_prefix, strlen(slash_prefix)));

    if (is_tft_campaign && mi.Cvar_Set) mi.Cvar_Set("fs_expansion", "1");
    return is_tft_campaign;
}

void SinglePlayerMenu_LoadSelectedSave(void) {
    PATHSTR map;
    cstring_t name;

    if (!SavedGames_Active() || saved_games.saves.selected >= saved_games.saves.count || !mi.GetSaveMap ||
        !mi.LoadSavedGame || UI_DialogWar3Visible(saved_games.dialog)) return;
    name = saved_games.saves.items[saved_games.saves.selected].path;
    /* A slot may have been removed or replaced while the chooser is open. */
    if (!SavedGames_NameSafe(name) || !mi.GetSaveMap(name, map, sizeof(map))) {
        SavedGames_Refresh();
        return;
    }
    SinglePlayerMenu_PrepareSavedGameMap(map);
    mi.LoadSavedGame(name);
}

void SinglePlayerMenu_ConfirmDeleteSave(void) {
    if (!SavedGames_Active() || saved_games.saves.selected >= saved_games.saves.count) return;
    UI_DialogWar3Show(saved_games.dialog, &(uiDialogWar3Config_t){
        .message = "Delete this saved game?",
        .icon = UI_DIALOG_WAR3_ICON_QUESTION,
        .buttons = UI_DIALOG_WAR3_BUTTONS_YES_NO,
        .yes_command = "menu_single_player_save_delete",
        .no_command = "menu_single_player_saved_games",
    });
}

void SinglePlayerMenu_DeleteSelectedSave(void) {
    char name[sizeof(saved_games.saves.items[0].path)];

    if (!SavedGames_Active() || saved_games.saves.selected >= saved_games.saves.count || !mi.DeleteSave ||
        !UI_DialogWar3Visible(saved_games.dialog)) return;
    snprintf(name, sizeof(name), "%s", saved_games.saves.items[saved_games.saves.selected].path);
    UI_DialogWar3Hide(saved_games.dialog);
    if (SavedGames_NameSafe(name) && mi.DeleteSave(name)) SavedGames_Refresh();
}
