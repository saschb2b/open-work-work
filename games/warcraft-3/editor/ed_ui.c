/*
 * ed_ui.c - World Editor's window parts as its own data describes them (ed_we.c): the menu bar (File, Edit, View,
 * Layer, Scenario, Advanced, Module), the toolbar with World Editor's icons, the terrain palette from UI\WorldEditData.txt,
 * the Open, Save As and save-changes dialogs placed by UI\WorldEditLayout.txt, the status bar, keyboard shortcuts and
 * test-play.
 * Menu items are a table: each runs one action, its key runs the same action from the keyboard, and a toolbar button
 * runs it too.
 */
#include "ed_chrome.h"
#include "ed_clickhelp.h"
#include "ed_dialogkeys.h"
#include "ed_dialog.h"
#include "ed_doodad.h"
#include "ed_escape.h"
#include "ed_filter.h"
#include "ed_folder.h"
#include "ed_gamecam.h"
#include "ed_grid.h"
#include "ed_tools.h"
#include "ed_miniwin.h"
#include "ed_objprops.h"
#include "ed_openlist.h"
#include "ed_overwrite.h"
#include "ed_playlog.h"
#include "ed_props.h"
#include "ed_testmap.h"
#include "ed_prefs.h"
#include "ed_newmap.h"
#include "ed_nudge.h"
#include "ed_object.h"
#include "ed_object_filter.h"
#include "ed_object_mark.h"
#include "ed_recent.h"
#include "ed_region.h"
#include "ed_scen.h"
#include "ed_search.h"
#include "ed_tables.h"
#include "ed_select.h"
#include "ed_clip.h"
#include "ed_sym.h"
#include "ed_mapcheck.h"
#include "ed_group.h"
#include "ed_unit.h"
#include "ed_viewsel.h"
#include "ed_melee.h"
#include "ed_meleetoast.h"
#include "ed_filecmd.h"
#include "ed_import.h"
#include "ed_sound.h"
#include "ed_misc.h"
#include "ed_status.h"
#include "ed_start.h"
#include "ed_fit.h"
#include "ed_workspace.h"
#include "ed_batch.h"
#include "ed_agent.h"
#include "ed_history.h"
#include "games/warcraft-3/common/terrain.h"
#include <ctype.h>
#include <limits.h>

#define ED_ITEM_H 22.0f    // pixels; a menu item's height
#define ED_PAD 6.0f        // pixels; room per menu row and around a menu's rows, beyond Nuklear's own spacing
#define ED_POPUP_W 320.0f  // pixels; an open menu's least width (Ed_MenuWidth): a short edit's Undo and its keys
#define ED_TITLE_PAD 16.0f // pixels; a menu title's room beside its text in the bar
#define ED_ICON 16.0f      // pixels; World Editor's toolbar icons (WorldEditUI) are 16 by 16
#define ED_LIST_H 300.0f   // pixels; the Open dialog's map list under StringDialog's field: World Editor opens maps
                           // with the system's file dialog, which WorldEditLayout.txt does not place
#define ED_PAL_PAD 2.0f    // pixels; around a palette icon inside its ButtonSize_Medium button, its push-button frame

typedef struct {
    edString_t label;
    SDL_Keycode key;             /* with Ctrl, unless plain; 0: none */
    void (*run)(void);
    bool (*can)(void);           /* NULL: always */
    edCmd_t const *(*cmd)(void); /* Undo and Redo: the edit they would apply, named after the label */
    bool plain;                  /* the key alone, as Delete and the layers' letters */
} edItem_t;

static void Ed_CmdSave(void);
static void Ed_CmdQuit(void);
static void Ed_CmdDelete(void);
static void Ed_CmdTerrain(void);
static void Ed_CmdDoodads(void);
static void Ed_CmdUnits(void);
static void Ed_CmdRegions(void);
static void Ed_CmdCameras(void);
static bool Ed_HasSelection(void);

/* TODO: World Editor 1.29.2's Ctrl+N, like its Ctrl+O and Ctrl+S, is in its own accelerator table, not in its data;
 * N is the letter WESTRING_MENU_NEW's English string underlines, not compared. */
static edItem_t const ed_file_items[] = {
    { S_MENU_NEW, SDLK_n, Ed_CmdNewMap },
    { S_MENU_OPEN, SDLK_o, Ed_CmdOpen },
    { S_MENU_SAVE, SDLK_s, Ed_CmdSave, Ed_HasMap },
    { S_MENU_SAVEAS, 0, Ed_CmdSaveAs, Ed_HasMap },
    { S_MENU_EDITPREFS, 0, Ed_PrefsOpen },
    { S_MENU_TESTMAP, SDLK_F9, Ed_TestPlay, Ed_HasMap },
    { S_MENU_VALIDATE, 0, Ed_CmdValidate, Ed_HasScript }, /* TODO: World Editor's menu for it is its code's */
    { S_MENU_EXIT, SDLK_q, Ed_CmdQuit },
};

static edItem_t const ed_edit_items[] = {
    { S_MENU_UNDO, SDLK_z, Ed_Undo, Ed_CanUndo, Ed_UndoCmd },
    { S_MENU_REDO, SDLK_y, Ed_Redo, Ed_CanRedo, Ed_RedoCmd },
    { S_MENU_CUT, SDLK_x, Ed_CmdCut, Ed_CanCopy },
    { S_MENU_COPY, SDLK_c, Ed_CmdCopy, Ed_CanCopy },
    { S_MENU_PASTE, SDLK_v, Ed_CmdPaste, Ed_CanPaste },
    { S_MENU_PASTE_FLIPH, 0, Ed_CmdPasteFlipH, Ed_CanPaste }, /* TODO: World Editor's keys for these four are its */
    { S_MENU_PASTE_FLIPV, 0, Ed_CmdPasteFlipV, Ed_CanPaste }, /* accelerator table's, not in its data: none here */
    { S_MENU_PASTE_ROTCW, 0, Ed_CmdPasteRotCW, Ed_CanPaste },
    { S_MENU_PASTE_ROTCCW, 0, Ed_CmdPasteRotCCW, Ed_CanPaste },
    { S_MENU_CLEAR, SDLK_DELETE, Ed_CmdDelete, Ed_HasSelection, NULL, true },
    { S_MENU_SELECTALL, SDLK_a, Ed_CmdSelectAll, Ed_CanSelectAll },
    { S_MENU_EDITPROPS, 0, Ed_CmdObjectProps, Ed_HasObjectProps },
    { S_MENU_VIEWSELECTION, ED_VIEWSEL_KEY, Ed_CmdViewSelection, Ed_HasSelection, NULL, true },
};

/* TODO: World Editor 1.29.2's keys for the layers are in its own accelerator table, not in its data; T, D, U, R and C
 * are the letters its menu items' strings underline (WESTRING_MENU_TERRAIN, _DOODADS, _UNITS, _REGIONS, _CAMERAS),
 * not compared. */
static edItem_t const ed_layer_items[] = {
    { S_MENU_TERRAIN, SDLK_t, Ed_CmdTerrain, Ed_HasMap, NULL, true },
    { S_MENU_DOODADS, SDLK_d, Ed_CmdDoodads, Ed_HasMap, NULL, true },
    { S_MENU_UNITS, SDLK_u, Ed_CmdUnits, Ed_HasMap, NULL, true },
    { S_MENU_REGIONS, SDLK_r, Ed_CmdRegions, Ed_HasMap, NULL, true },
    { S_MENU_CAMERAS, SDLK_c, Ed_CmdCameras, Ed_HasMap, NULL, true },
};

/* World Editor's Scenario menu: the Map Properties dialog on each of its pages, then the Scenario dialog on each of its
 * (TODO: its Map Preferences item is left out with the Preferences page, ed_props.c). TODO: World Editor 1.29.2's order
 * of the Scenario menu is in its own menu resource; this is WorldEditStrings.txt's order of the items' strings, not
 * compared. */
static edItem_t const ed_scenario_items[] = {
    { S_MENU_MAPDESCRIPTION, 0, Ed_CmdMapDescription, Ed_HasProps },
    { S_MENU_MAPOPTIONS, 0, Ed_CmdMapOptions, Ed_HasProps },
    { S_MENU_MAPSIZE, 0, Ed_CmdMapSize, Ed_HasProps },
    { S_MENU_LOADSCREEN, 0, Ed_CmdLoadScreen, Ed_HasProps },
    { S_MENU_PROLOGUE, 0, Ed_CmdPrologue, Ed_HasProps },
    { S_MENU_PLAYERPROPS, 0, Ed_CmdPlayers, Ed_HasProps },
    { S_MENU_FORCEPROPS, 0, Ed_CmdForces, Ed_HasProps },
    { S_MENU_ALLYPRIPROPS, 0, Ed_CmdAllyPriorities, Ed_HasProps },
    { S_MENU_TECHPROPS, 0, Ed_CmdTechtree, Ed_HasProps },
    { S_MENU_ABILITIES, 0, Ed_CmdAbilities, Ed_HasProps },
    { S_MENU_UPGRADEPROPS, 0, Ed_CmdUpgrades, Ed_HasProps },
};

/* World Editor's Advanced menu, as far as the editor has its items, in its order (WorldEditStrings.txt's). */
static edItem_t const ed_advanced_items[] = {
    { S_MENU_MODTILESET, 0, Ed_CmdModifyTileset, Ed_HasMap },
    { S_MENU_RANDOMGROUPS, 0, Ed_CmdRandomGroups, Ed_HasProps },
    { S_MENU_ITEMTABLES, 0, Ed_CmdItemTables, Ed_CanItemTables },
    { S_MENU_REPLACETILES, 0, Ed_CmdReplaceTiles, Ed_HasMap },
    { S_MENU_REPLACECLIFFTYPE, 0, Ed_CmdReplaceCliffs, Ed_HasMap },
    { S_MENU_GAMECONSTANTS, 0, Ed_CmdGameConstants, Ed_HasMap },
    { S_MENU_GAMEINTERFACE, 0, Ed_CmdGameInterface, Ed_HasMap },
    { S_MENU_RESETTEXVAR, 0, Ed_CmdResetVariations, Ed_HasMap },
};

/* World Editor's Module menu in its order (WorldEditStrings.txt's WESTRING_MENU_MODULE_* run), as far as the editor has
 * the modules: its Terrain Editor is the main window, its Campaign Editor, Object Manager and AI Editor are not built.
 * TODO: World Editor 1.29.2's F4 for the Trigger Editor, F5 for the Sound Editor, F6 for the Object Editor and F12 for
 * the Import Manager are its accelerator table's, not in its data. */
static edItem_t const ed_module_items[] = {
    { S_MENU_MODULE_SCRIPTS, SDLK_F4, Ed_CmdScriptsToggle, Ed_HasMap, NULL, true }, /* a map without a script gets one */
    { S_MENU_MODULE_SOUND, SDLK_F5, Ed_SoundOpen, Ed_HasMap, NULL, true },
    { S_MENU_OBJECTEDITOR, SDLK_F6, Ed_ObjOpen, Ed_ObjCan, NULL, true },
    { S_MENU_IMPORTMANAGER, SDLK_F12, Ed_ImportOpen, Ed_HasMap, NULL, true },
    { S_MENU_CLOSEMODULE, 0, Ed_CmdCloseModule, Ed_ScriptShown },
};

/* The Advanced menu's rows after its items: the Symmetry modes, then Map Check. */
static void Ed_AdvancedMore(void) { Ed_SymMenu(), Ed_MapCheckMenu(); }

#define ED_MENUS 7 // File, Edit, View, Layer, Scenario, Advanced, Module: World Editor's order, as far as it goes
static struct {
    edString_t title;
    edItem_t const *items; /* NULL: the View menu, a toggle per overlay */
    uint32_t count;
    void (*more)(void);    /* rows a feature draws after the items (Ed_MenuRow), NULL for none */
    uint32_t rows;         /* how many */
} const ed_menus[ED_MENUS] = {
    { S_MENU_FILE, ed_file_items, sizeof(ed_file_items) / sizeof(*ed_file_items) },
    { S_MENU_EDIT, ed_edit_items, sizeof(ed_edit_items) / sizeof(*ed_edit_items), Ed_NudgeMenu, ED_NUDGE_ROWS },
    { S_MENU_VIEW, NULL, LAYER_COUNT + 3 + ED_GRID_ROWS }, /* and click helpers, Snap to Game Camera, View Entire Map, grid */
    { S_MENU_LAYER, ed_layer_items, sizeof(ed_layer_items) / sizeof(*ed_layer_items) },
    { S_MENU_SCENARIO, ed_scenario_items, sizeof(ed_scenario_items) / sizeof(*ed_scenario_items) },
    { S_MENU_ADVANCED, ed_advanced_items, sizeof(ed_advanced_items) / sizeof(*ed_advanced_items), Ed_AdvancedMore, ED_SYM_ROWS + ED_MAPCHECK_ROWS },
    { S_MENU_MODULE, ed_module_items, sizeof(ed_module_items) / sizeof(*ed_module_items) },
};

/* World Editor's toolbar as far as the shell has its actions, in its order and groups; each icon is a key of
 * UI\WorldEditData.txt's [WorldEditArt]. */
static struct {
    edItem_t const *item; /* NULL: the gap between two groups */
    edString_t tip;
    cstring_t art;
} const ed_tools[ED_TOOLBAR_SLOTS] = {
    { &ed_file_items[0], S_TOOLBAR_NEW, "ToolBarIcon_New" },
    { &ed_file_items[1], S_TOOLBAR_OPEN, "ToolBarIcon_Open" },
    { &ed_file_items[2], S_TOOLBAR_SAVE, "ToolBarIcon_Save" },
    { NULL },
    { &ed_edit_items[2], S_TOOLBAR_CUT, "ToolBarIcon_Cut" },
    { &ed_edit_items[3], S_TOOLBAR_COPY, "ToolBarIcon_Copy" },
    { &ed_edit_items[4], S_TOOLBAR_PASTE, "ToolBarIcon_Paste" },
    { NULL },
    { &ed_edit_items[0], S_TOOLBAR_UNDO, "ToolBarIcon_Undo" },
    { &ed_edit_items[1], S_TOOLBAR_REDO, "ToolBarIcon_Redo" },
    { NULL },
    { &ed_file_items[4], S_TOOLBAR_TESTMAP, "ToolBarIcon_TestMap" },
};

/* The palettes the Layer menu shows in the terrain palette's place, at least its width. */
static void (*const ed_palettes[PALETTE_COUNT])(float min_w) = {
    [PALETTE_DOODADS] = Ed_DoodadPalette,
    [PALETTE_UNITS] = Ed_UnitPalette,
    [PALETTE_REGIONS] = Ed_RegionPalette,
    [PALETTE_CAMERAS] = Ed_CameraPalette,
};

static struct nk_style_button ed_tool;                         /* a flat toolbar button, Ed_UIInit */
static struct nk_style_button ed_pal_button;                   /* a terrain palette button, Ed_UIInit */

/* The edit Undo or Redo names, by command and layer, as World Editor's Edit menu names it; a terrain or tileset edit
 * has no layer (0). A region's or camera's move is a modify: World Editor's strings have no translate for them. */
static edString_t const ed_cmd_names[CMD_COUNT][LAYER_COUNT] = {
    [CMD_MOVE] = { [LAYER_DOODADS] = S_UNDO_TRANSLATE_DOODAD, [LAYER_UNITS] = S_UNDO_TRANSLATE_UNIT },
    [CMD_DELETE] = { [LAYER_DOODADS] = S_UNDO_DELETE_DOODAD, [LAYER_UNITS] = S_UNDO_DELETE_UNIT,
                     [LAYER_REGIONS] = S_UNDO_DELETE_REGION, [LAYER_CAMERAS] = S_UNDO_DELETE_CAMERA },
    [CMD_MODIFY] = { [LAYER_DOODADS] = S_UNDO_MODIFY_DOODAD, [LAYER_UNITS] = S_UNDO_MODIFY_UNIT,
                     [LAYER_REGIONS] = S_UNDO_MODIFY_REGION, [LAYER_CAMERAS] = S_UNDO_MODIFY_CAMERA },
    [CMD_OBJECTS] = { [LAYER_DOODADS] = S_MENU_OBJECTEDITOR }, /* TODO: World Editor has no undo name for it */
    [CMD_PLACE] = { [LAYER_DOODADS] = S_UNDO_ADD_DOODAD, [LAYER_UNITS] = S_UNDO_ADD_UNIT,
                    [LAYER_REGIONS] = S_UNDO_ADD_REGION, [LAYER_CAMERAS] = S_UNDO_ADD_CAMERA },
    [CMD_SCRIPT] = { [LAYER_DOODADS] = S_UNDO_MODIFY_TRIGGER }, /* TODO: not compared with World Editor's Undo */
    [CMD_RESIZE] = { [LAYER_DOODADS] = S_MAPPROPS }, /* TODO: World Editor has no undo name for it */
    [CMD_MISC] = { S_MISCDATA, S_SKINDATA }, /* by w3MiscKind_t; TODO: World Editor has no undo name for them */
    [CMD_TERRAIN] = { [LAYER_DOODADS] = S_UNDO_TERRAIN_BRUSH },
    [CMD_TILESET] = { [LAYER_DOODADS] = S_UNDO_MODIFY_TILESET },
    [CMD_REPLACE_TILES] = { [LAYER_DOODADS] = S_UNDO_REPLACE_TILES },
    [CMD_REPLACE_CLIFFS] = { [LAYER_DOODADS] = S_UNDO_REPLACE_CLIFFTYPE },
};

/* The terrain palette's rows, each under its label: the textures, the cliff brushes and the cliff types, the height
 * brushes, the shapes, the chosen shape's sizes. TODO: World Editor 1.29.2's order of the sections is in its own
 * dialog resource, not in its data; this one is not compared. */
static struct {
    edString_t label;
    edPalSection_t pal; /* the sizes: PAL_SIZE_CIRCLE, then the chosen shape's section */
} const ed_palette_rows[] = {
    { S_BRUSH_TEXTURE, PAL_TEXTURE },
    { S_BRUSH_CLIFF, PAL_CLIFF },
    { S_BRUSH_CLIFFTYPE, PAL_CLIFFTYPE },
    { S_BRUSH_HEIGHT, PAL_HEIGHT },
    { S_BRUSHSHAPE, PAL_SHAPE },
    { S_BRUSHSIZE, PAL_SIZE_CIRCLE },
};

/* One of the open map's tile lists that make a palette section (Ed_PaletteOpen): Apply Texture's ground tiles, Cliff
 * Type's cliff types. */
typedef struct {
    edPalSection_t pal;
    uint32_t const *ids;     /* the map's list */
    uint32_t count, max;     /* max: the buttons the section takes */
    edButton_t const *table; /* ed.tiles or ed.cliffs */
    uint32_t rows;
    cstring_t file, what;    /* the table and the list, for the log */
} edMapTiles_t;

bool Ed_HasMap(void) { return ed.doc.open; }
static bool Ed_HasSelection(void) { return ed.doc.open && ed.sel.index >= 0; }
static void Ed_CmdDelete(void) { Ed_SelDelete(); }
static void Ed_CmdQuit(void) { Ed_Ask(AFTER_QUIT); }
/* A layer's palette in the palette window; the other palette's tool goes down. */
static void Ed_CmdTerrain(void) { edd.palette = PALETTE_TERRAIN, edd.object = edu.object = -1, Ed_WorkspaceShowPalette(); }
static void Ed_CmdDoodads(void) { edd.palette = PALETTE_DOODADS, ed.brush.tool = edu.object = -1, Ed_WorkspaceShowPalette(); }
static void Ed_CmdUnits(void) { edd.palette = PALETTE_UNITS, ed.brush.tool = edd.object = -1, Ed_WorkspaceShowPalette(); }
static void Ed_CmdRegions(void) { edd.palette = PALETTE_REGIONS, ed.brush.tool = edd.object = edu.object = -1, Ed_WorkspaceShowPalette(); }
static void Ed_CmdCameras(void) { edd.palette = PALETTE_CAMERAS, ed.brush.tool = edd.object = edu.object = -1, Ed_WorkspaceShowPalette(); }

/* A titled window's title bar, in pixels: the font and the header's paddings. */
float Ed_TitleH(void) {
    struct nk_style_window const *s = &ed.nk->style.window;
    return ed.nk->style.font->height + 2 * (s->header.padding.y + s->header.label_padding.y);
}

float Ed_TextWidth(cstring_t text) {
    struct nk_user_font const *font = ed.nk->style.font;
    return font->width(font->userdata, font->height, text, (int)strlen(text));
}

/* The toolbar's icons from the data ([WorldEditArt]) as the renderer's textures; a missing file is the renderer's
 * placeholder, which R_LoadTexture logs, a missing key no icon, logged here. Windows keeps the face of what cannot be
 * used and greys its text (Ed_Grey), where Nuklear's disabled widgets scale their colours, darkening the face and
 * leaving black text black; so the factors are 1. A toolbar button is flat until the pointer is on it. */
void Ed_UIInit(void) {
    struct nk_style *s = &ed.nk->style;
    char *text = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    Ed_ArtIconsReset();
    FOR_LOOP(i, ED_TOOLBAR_SLOTS) {
        cstring_t const icon = ok && ed_tools[i].item ? Stb_IniCacheFind(&ini, "WorldEditArt", ed_tools[i].art) : NULL;
        if (ok && ed_tools[i].item && !icon)
            fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n", ed_tools[i].art);
        ed.icons[i] = icon ? Ed_ArtIcon(icon) : 0;
    }
    Ed_ToolsInit(ok ? &ini : NULL);
    Ed_ObjMarkInit(ok ? &ini : NULL);
    Stb_IniCacheFree(&ini), free(text);
    FOR_LOOP(p, PAL_COUNT) FOR_LOOP(i, ed.pal[p].count) { /* tiles are the game's art, the brushes World Editor's */
        cstring_t const icon = ed.pal[p].rows[i].icon;
        bool const tile = p == PAL_TEXTURE || p == PAL_CLIFFTYPE;
        ed.pal[p].rows[i].gl = tile ? ed.re->GetTextureGLName(ed.re->LoadTexture(icon)) : Ed_ArtIcon(icon);
    }
    FOR_LOOP(i, edd.num_cats) edd.cats[i].b.gl = ed.re->GetTextureGLName(ed.re->LoadTexture(edd.cats[i].b.icon));
    edr.icon_gl = edr.icon[0] ? ed.re->GetTextureGLName(ed.re->LoadTexture(edr.icon)) : 0;
    s->text.disabled_factor = s->button.disabled_factor = 1.0f;
    s->contextual_button.disabled_factor = s->menu_button.disabled_factor = 1.0f;
    s->checkbox.disabled_factor = s->option.disabled_factor = s->combo.disabled_factor = 1.0f;
    ed_tool = s->button, ed_tool.normal = nk_style_item_color(nk_rgba(0, 0, 0, 0)), ed_tool.border = 0;
    ed_tool.padding = nk_vec2((ED_TOOL_W - ED_ICON) / 2, (ED_TOOL_W - ED_ICON) / 2);
    ed_pal_button = s->button, ed_pal_button.padding = nk_vec2(ED_PAL_PAD, ED_PAL_PAD);
}

/* Greys menu items and controls using the active theme's disabled text token. */
void Ed_Grey(bool on) {
    struct nk_style *s = &ed.nk->style;
    struct nk_color const grey = Edp_Theme()->text_disabled;
    struct nk_color *const text[] = { &s->text.color, &s->contextual_button.text_normal,
                                      &s->contextual_button.text_hover, &s->contextual_button.text_active,
                                      &s->menu_button.text_normal, &s->menu_button.text_hover,
                                      &s->menu_button.text_active, &s->button.text_normal, &s->button.text_hover,
                                      &s->button.text_active, &s->checkbox.text_normal, &s->checkbox.text_hover,
                                      &s->checkbox.text_active, &s->option.text_normal, &s->option.text_hover,
                                      &s->option.text_active, &s->combo.label_normal, &s->combo.label_hover,
                                      &s->combo.label_active };
    if (on) nk_widget_disable_begin(ed.nk);
    FOR_LOOP(i, sizeof(text) / sizeof(*text))
        if (on) nk_style_push_color(ed.nk, text[i], grey);
        else nk_style_pop_color(ed.nk);
    if (!on) nk_widget_disable_end(ed.nk);
}

static void Ed_ListMap(cstring_t path, void *user) {
    if (ed.num_maps < ED_MAX_MAPS) snprintf(ed.maps[ed.num_maps++], sizeof(*ed.maps), "%s", path);
    (void)user;
}

void Ed_CmdOpen(void) {
    if (!ed.maps && !(ed.maps = malloc(ED_MAX_MAPS * sizeof(*ed.maps)))) {
        Ed_Fail(S_ERROR_SYSTEM, "", "out of memory for the map list");
        return;
    }
    ed.num_maps = 0;
    ed.ei.FS_ListMaps(Ed_ListMap, NULL);
    Ed_FolderName(ED_FOLDER_OPEN, "", "", ed.name, sizeof(ed.name)); /* the folder last opened from, as a filter */
    ed.dialog = DLG_OPEN, ed.focus = true;
}

/* Save As suggests the map's own path; for a map inside an archive, which is saved as a copy, its name in the folder
 * last saved to (ed_folder.c), below Maps the first time. */
void Ed_CmdSaveAs(void) {
    cstring_t const back = strrchr(ed.doc.path, '\\'), fore = strrchr(ed.doc.path, '/');
    cstring_t const base = back > fore ? back + 1 : fore ? fore + 1 : ed.doc.path;
    if (!ed.doc.disk[0]) Ed_FolderName(ED_FOLDER_SAVE, "Maps", base, ed.name, sizeof(ed.name));
    else if (snprintf(ed.name, sizeof(ed.name), "%s", ed.doc.path) >= (int)sizeof(ed.name)) ed.name[0] = '\0';
    ed.dialog = DLG_SAVE_AS, ed.focus = true;
}

static void Ed_CmdSave(void) {
    if (!ed.doc.disk[0]) Ed_CmdSaveAs();
    else Ed_Save();
}

/* What waited for the save-changes question, now that it is answered (or there was nothing to ask). */
static void Ed_Finish(void) {
    edAfter_t const after = ed.after;
    ed.after = AFTER_NONE, ed.dialog = DLG_NONE;
    if (after == AFTER_OPEN) Ed_Open(ed.pending);
    else if (after == AFTER_NEW) Ed_NewMapDialog();
    else if (after == AFTER_QUIT) ed.quit = true;
}

void Ed_Ask(edAfter_t after) {
    ed.after = after;
    if (Ed_Dirty()) ed.dialog = DLG_DISCARD;
    else Ed_Finish();
}

void Ed_Shortcut(SDL_Event const *e) {
    bool const ctrl = e->key.keysym.mod & KMOD_CTRL;
    if (Ed_ObjShortcut(e) || Ed_TrigShortcut(e) || Ed_ImportShortcut(e) || Ed_SoundShortcut(e) || Ed_GameCamKey(e) || Ed_NudgeShortcut(e) || Ed_ToolsKey(e) || Ed_SymKey(e)) return;
    if (e->key.keysym.sym == SDLK_ESCAPE && Ed_ScriptEscape()) return; /* the script window's: it closes */
    if (e->key.keysym.sym == SDLK_ESCAPE)
        ed.sel.index = -1, ed.brush.tool = -1, edd.object = edu.object = -1, edr.add = false, Ed_ClipCancel();
    FOR_LOOP(m, ED_MENUS) FOR_LOOP(i, ed_menus[m].items ? ed_menus[m].count : 0) {
        edItem_t const *it = &ed_menus[m].items[i];
        /* the text takes plain keys that type or edit (the letters, Delete), not a function key (SDL's keycodes
         * without a character have SDLK_SCANCODE_MASK): F4 closes the window with the caret in its text too */
        bool const plain = it->plain && !(Ed_ScriptTyping() && !(it->key & SDLK_SCANCODE_MASK));
        if (it->key && it->key == e->key.keysym.sym && ctrl == !plain && (!it->can || it->can())) {
            it->run();
            return;
        }
    }
    Ed_ObjFilterCtrlF(e); /* Ctrl+F no window took: the Object Editor's filter while it is open */
}

/* Test-play: the document as it is now, written as Maps\Test\<name> in the user's folder (<name> Preferences' Copied
 * Map File when one is set), started in the game as a process of its own. The document keeps its own path and its
 * unsaved state. */
void Ed_TestPlay(void) {
    PATHSTR test, name;
    cstring_t const *args;
    uint32_t count;
    cstring_t const back = strrchr(ed.doc.path, '\\'), fore = strrchr(ed.doc.path, '/');
    cstring_t const base = back > fore ? back + 1 : fore ? fore + 1 : ed.doc.path;
    if (!Ed_ScriptReady(true)) return;
    bool const fits = Ed_PrefsTestName(base, name, sizeof(name));
    if (!fits || snprintf(test, sizeof(test), "Maps\\Test\\%s", name) >= (int)sizeof(test)) {
        Ed_Fail(S_ERROR_CANTEXECUTE, base, "the name is too long for a test copy");
        return;
    }
    if (!Ed_WriteCopy(test) || !Ed_TestPlayArgs(test, &args, &count)) return;
    if (ed.ei.StartGame(args, count)) ed.status[0] = '\0', Ed_PlayLogStart(test); /* its log in the Play tab */
    else Ed_Fail(S_ERROR_CANTEXECUTE, test, "the game did not start");
}

/* The name of an edit: a properties edit's dialog title (TODO: World Editor's strings have no undo name for one),
 * else by command and layer. */
static edString_t Ed_CmdName(edCmd_t const *cmd) {
    edString_t own;
    cmd = Ed_GroupNamed(cmd, &own); /* a group's own name, else its first edit's */
    if (own != S_COUNT) return own;
    if (cmd->kind == CMD_FILES) return cmd->rec.files->title; /* TODO: as a properties edit, its module's name */
    return cmd->kind == CMD_PROPS ? cmd->rec.props->name : ed_cmd_names[cmd->kind][cmd->layer];
}

/* The name as text: an Object Editor edit's says what it changed (ed_object_undo.c), a Trigger Editor edit's is one of
 * that module's own strings; an AI request's or a named batch's says so (ed_batch.c). */
cstring_t Ed_CmdText(edCmd_t const *cmd) {
    bool const objs = cmd->kind == CMD_OBJECTS && cmd->rec.objs->name[0];
    cstring_t const name = objs ? cmd->rec.objs->name : cmd->kind == CMD_TRIGGERS ? Ed_TrigCmdName(cmd->rec.trig)
                         : Ed_Text(Ed_CmdName(cmd));
    return Ed_BatchText(cmd, name);
}

/* An item as the menu shows it: its string, then the edit Undo or Redo would apply; its keys as World Editor writes
 * them (Ctrl+Z, Delete). */
static void Ed_ItemText(edItem_t const *it, char *label, size_t size, char *keys, size_t ksize) {
    edCmd_t const *cmd = it->cmd ? it->cmd() : NULL;
    cstring_t const key = it->key == SDLK_DELETE ? Ed_Text(S_HOTKEY_DELETE)
                        : it->key == SDLK_HOME ? Ed_Text(S_HOTKEY_HOME) : SDL_GetKeyName(it->key);
    if (cmd) snprintf(label, size, "%s %s", Ed_Text(it->label), Ed_CmdText(cmd));
    else snprintf(label, size, "%s", Ed_Text(it->label));
    if (!it->key) keys[0] = '\0';
    else snprintf(keys, ksize, "%s%s", it->plain ? "" : Ed_Text(S_HOTKEY_CTRL), key);
}

/* One row of an open menu: its text, its keys at the right, greyed while it cannot run. True when it was clicked. */
bool Ed_MenuRow(cstring_t label, cstring_t keys, bool can) {
    nk_layout_row(ed.nk, NK_DYNAMIC, ED_ITEM_H, 2, (float[]){ 0.72f, 0.28f });
    if (!can) Ed_Grey(true);
    bool const hit = nk_menu_item_label(ed.nk, label, NK_TEXT_LEFT);
    nk_label(ed.nk, keys, NK_TEXT_RIGHT);
    if (!can) Ed_Grey(false);
    return hit;
}

static void Ed_Menu(edItem_t const *items, uint32_t count) {
    FOR_LOOP(i, count) {
        char label[2 * ED_MAX_STRING], keys[2 * ED_MAX_STRING]; /* the item and its edit; Ctrl+ and the key */
        Ed_ItemText(&items[i], label, sizeof(label), keys, sizeof(keys));
        if (Ed_MenuRow(label, keys, !items[i].can || items[i].can())) items[i].run();
    }
}

/* An open menu's width: ED_POPUP_W, or as wide as its longest item needs in its column (an Undo that names an Object
 * Editor edit, "Undo Footman: Hit Points 420 -> 500"), as a Windows menu grows to its longest item. Nuklear cut such
 * an item where the fixed width ended. */
static float Ed_MenuWidth(edItem_t const *items, uint32_t count) {
    float w = ED_POPUP_W;
    FOR_LOOP(i, items ? count : 0) {
        char label[2 * ED_MAX_STRING], keys[2 * ED_MAX_STRING];
        Ed_ItemText(&items[i], label, sizeof(label), keys, sizeof(keys));
        w = MAX(w, (Ed_TextWidth(label) + ED_TITLE_PAD) / 0.72f + 2 * ed.nk->style.window.popup_padding.x);
    }
    return w;
}

static void Ed_ViewMenu(void) {
    nk_layout_row(ed.nk, NK_DYNAMIC, ED_ITEM_H, 2, (float[]){ 0.72f, 0.28f }); /* the toggle, its key */
    FOR_LOOP(i, LAYER_COUNT) nk_checkbox_label(ed.nk, Ed_Text(ed_places[i].name), &ed.layers[i]), Ed_ToolsViewKey(i);
    Ed_ClickHelpMenu(), nk_spacing(ed.nk, 1); /* a toggle in the layers' rows, without a key */
    Ed_GameCamMenu();
    Ed_ViewEntireMapMenu();
    Ed_GridMenu();
}

/* The bars' window flags. While a dialog is up they take no input: Nuklear makes the window under a resting pointer
 * its active one, and every other window read-only, so with the pointer on a bar the dialog's field took no typing. */
nk_flags Ed_BarFlags(void) {
    return NK_WINDOW_NO_SCROLLBAR | (ed.dialog != DLG_NONE || Edp_PaletteIsOpen() ? NK_WINDOW_NO_INPUT : 0);
}

/* Top bar: menus on the left, modern Workspace Preset pills, Ctrl+K Search trigger and Theme toggle on the right. */
static void Ed_MenuBar(void) {
    struct nk_context *nk = ed.nk;
    edpTheme_t const *t = Edp_Theme();
    edpDock_t *dock = Ed_WorkspaceDock();
    bool const modal = ed.dialog != DLG_NONE || Edp_PaletteIsOpen();
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->chrome));
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(6.0f, 3.0f));
    if (nk_begin(nk, "menubar", dock->rects.menu, Ed_BarFlags())) {
        if (modal) Ed_Grey(true);
        nk_menubar_begin(nk);
        float const row_h = ED_MENU_H - 6.0f;
        float menus_w = 0.0f;
        FOR_LOOP(m, ED_MENUS) menus_w += Ed_TextWidth(Ed_Text(ed_menus[m].title)) + ED_TITLE_PAD + nk->style.window.spacing.x;
        cstring_t ws[EDP_WS_COUNT];
        FOR_LOOP(w, EDP_WS_COUNT) ws[w] = Edp_WorkspaceName((edpWorkspace_t)w);
        float const seg_w = Edp_SegmentedWidth(nk, ws, EDP_WS_COUNT);
        float const right_w = seg_w + ED_SEARCH_W + ED_THEME_W + 4 * nk->style.window.spacing.x;
        float const gap = MAX(8.0f, (float)ed.window.width - menus_w - right_w - 18.0f);
        nk_layout_row_begin(nk, NK_STATIC, row_h, ED_MENUS + EDP_WS_COUNT + 3);
        FOR_LOOP(m, ED_MENUS) {
            cstring_t const title = Ed_Text(ed_menus[m].title);
            uint32_t const rows = ed_menus[m].count + ed_menus[m].rows + (m ? 0 : Ed_RecentCount());
            float const h = rows * (ED_ITEM_H + ED_PAD) + 3 * ED_PAD;
            nk_layout_row_push(nk, Ed_TextWidth(title) + ED_TITLE_PAD);
            if (!nk_menu_begin_label(nk, title, NK_TEXT_CENTERED, nk_vec2(Ed_MenuWidth(ed_menus[m].items, ed_menus[m].count), h))) continue;
            Ed_EscapePopup();
            if (ed_menus[m].items) Ed_Menu(ed_menus[m].items, ed_menus[m].count);
            else Ed_ViewMenu();
            if (ed_menus[m].more) ed_menus[m].more();
            if (!m) Ed_RecentMenu(ED_ITEM_H);
            nk_menu_end(nk);
        }
        nk_layout_row_push(nk, gap), nk_spacing(nk, 1);
        int const pick = Edp_Segmented(nk, ws, EDP_WS_COUNT, (int)dock->preset);
        if (pick >= 0) Ed_WorkspaceApplyPreset((edpWorkspace_t)pick);
        nk_layout_row_push(nk, ED_SEARCH_W);
        if (Edp_SearchTrigger(nk, "Search commands", "Ctrl+K")) Edp_PaletteOpen();
        nk_layout_row_push(nk, ED_THEME_W);
        if (Edp_ButtonPill(nk, Edp_ThemeId() == EDP_THEME_DARK ? "Light" : "Dark", false)) Ed_WorkspaceToggleTheme();
        nk_layout_row_end(nk);
        nk_menubar_end(nk);
        if (modal) Ed_Grey(false);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
}

/* One toolbar button: its icon, its tooltip while the pointer rests on it. While its action cannot run it is only its
 * icon, faded, where the button would draw it. True when it was clicked. */
bool Ed_ToolButton(uint32_t gl, cstring_t tip, bool can) {
    struct nk_image const img = nk_image_id((int)gl);
    float const m = ed_tool.padding.x;
    struct nk_rect r;
    if (nk_widget_is_hovered(ed.nk)) Ed_Tooltip(tip);
    if (can) return nk_button_image_styled(ed.nk, &ed_tool, img);
    if (nk_widget(&r, ed.nk)) {
        struct nk_rect const icon = nk_rect(r.x + m, r.y + m, r.w - 2 * m, r.h - 2 * m);
        nk_draw_image(nk_window_get_canvas(ed.nk), icon, &img, nk_rgba(255, 255, 255, ED_TOOL_FADE));
    }
    return false;
}

static void Ed_Tool(uint32_t slot, bool modal) {
    edItem_t const *it = ed_tools[slot].item;
    if (Ed_ToolButton(ed.icons[slot], Ed_Text(ed_tools[slot].tip), !modal && (!it->can || it->can()))) it->run();
}

static void Ed_Toolbar(void) {
    struct nk_context *nk = ed.nk;
    edpTheme_t const *t = Edp_Theme();
    edpDock_t *dock = Ed_WorkspaceDock();
    bool const modal = ed.dialog != DLG_NONE || Edp_PaletteIsOpen();
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->surface_alt));
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(6.0f, 6.0f));
    if (nk_begin(nk, "toolbar", dock->rects.toolbar, Ed_BarFlags())) {
        uint32_t const play = ED_TOOLBAR_SLOTS - 1;
        edItem_t const *it = ed_tools[play].item;
        /* the gap before Test Map becomes the spacer that centres it (ed_chrome.c); its options' arrow takes 1 slot
         * (ed_testmap.c), the dock toggles 4 */
        nk_layout_row_begin(nk, NK_STATIC, ED_TOOL_W, ED_TOOLBAR_SLOTS + ED_TOOLS_MORE + 1 + 4);
        FOR_LOOP(i, play - 1) {
            nk_layout_row_push(nk, ed_tools[i].item ? ED_TOOL_W : ED_TOOL_GAP);
            if (ed_tools[i].item) Ed_Tool(i, modal);
            else Edp_ToolbarSeparator(nk);
        }
        /* World Editor's order: the Selection Brush and the modules after Redo; Test Map, its last, at the centre */
        Ed_ToolsMore(modal);
        if (Ed_ChromePlay(ed.icons[play], Ed_Text(ed_tools[play].tip), !modal && (!it->can || it->can()))) it->run();
        Ed_TestMapButton(!modal && (!it->can || it->can()));
        Ed_ChromeDocks(dock);
        nk_layout_row_end(nk);
        struct nk_rect const r = dock->rects.toolbar;
        nk_fill_rect(nk_window_get_canvas(nk), nk_rect(r.x, r.y + r.h - 1.0f, r.w, 1.0f), 0.0f, t->border_subtle);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
}

/* One of the open map's tile lists as its palette section's buttons, in war3map.w3e's order, as a table of the data
 * names and draws them; the section takes the first max (the rest logged), and a tile the table lacks shows its id and
 * no picture (logged). */
static void Ed_MapTiles(edMapTiles_t const *m) {
    edPalette_t *pal = &ed.pal[m->pal];
    memset(pal, 0, sizeof(*pal));
    if (m->count > m->max)
        fprintf(stderr, "editor: %s has %u %s; the palette shows %u\n", ed.doc.path, m->count, m->what, m->max);
    FOR_LOOP(i, MIN(m->count, m->max)) {
        edButton_t *b = &pal->rows[pal->count++];
        FOR_LOOP(r, m->rows) if (m->table[r].value == m->ids[i] && !b->text[0]) *b = m->table[r];
        if (b->text[0]) continue;
        snprintf(b->text, sizeof(b->text), "%.4s", (char const *)&m->ids[i]), b->value = m->ids[i];
        fprintf(stderr, "editor: %s has no %s, one of the %s of %s\n", m->file, b->text, m->what, ed.doc.path);
    }
}

/* Apply Texture and Cliff Type for the open map: its ground tiles and the [MiscBrushes] after them (Blight, Boundary,
 * Remove Boundary), its cliff types (at most the 15 a vertex's cliff nibble names, BZ_WC3_NO_CLIFF_TEXTURE meaning
 * none), each texture's GL name and size for its button. A texture brush chosen for the map before goes down, and the
 * cliff brushes give the first cliff type. Modify Tileset calls it again for the map's new lists. */
void Ed_PaletteOpen(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edPalette_t *tex = &ed.pal[PAL_TEXTURE];
    edMapTiles_t const lists[2] = {
        { PAL_TEXTURE, w3e->grounds, ARRAY_COUNT(w3e->grounds), ED_MAX_TILES, ed.tiles, ARRAY_COUNT(ed.tiles),
          "TerrainArt\\Terrain.slk", "ground tiles" },
        { PAL_CLIFFTYPE, w3e->cliffs, ARRAY_COUNT(w3e->cliffs), ED_MAX_CLIFFS, ed.cliffs, ARRAY_COUNT(ed.cliffs),
          "TerrainArt\\CliffTypes.slk", "cliff types" },
    };
    if (ed.brush.tool >= BRUSH_TILE && ed.brush.tool <= BRUSH_UNBOUNDARY) ed.brush.tool = -1;
    ed.brush.cliff = 0;
    FOR_LOOP(k, 2) Ed_MapTiles(&lists[k]);
    FOR_LOOP(i, ed.misc.count) tex->rows[tex->count++] = ed.misc.rows[i];
    FOR_LOOP(k, 2) {
        edPalette_t *pal = &ed.pal[lists[k].pal];
        FOR_LOOP(i, pal->count) {
            edButton_t *b = &pal->rows[i];
            texture_t *tex = b->icon[0] ? ed.re->LoadTexture(b->icon) : NULL;
            if (tex) b->gl = ed.re->GetTextureGLName(tex), b->atlas = ed.re->GetTextureSize(tex);
        }
    }
}

/* Whether Apply Texture's row i is one of the [MiscBrushes] (Blight, Boundary, Remove Boundary), which follow the
 * map's tiles; its value is its brush. */
static bool Ed_MiscRow(uint32_t i) { return i >= MIN(ARRAY_COUNT(ed.doc.w3e->grounds), ED_MAX_TILES); }

/* One palette button: its icon, a terrain texture's upper-left cell, its tooltip while the pointer rests on it,
 * SelectedButtonOverlay over it when it is the chosen one. True when it was clicked. */
bool Ed_PalButton(edButton_t const *b, bool chosen) {
    struct nk_rect const r = nk_widget_bounds(ed.nk);
    float const cell = (float)b->atlas.height / ED_CELLS_PER_SIDE;
    struct nk_image const img = b->atlas.width ? nk_subimage_id((int)b->gl, (nk_ushort)b->atlas.width,
                                                                 (nk_ushort)b->atlas.height, nk_rect(0, 0, cell, cell))
                                               : nk_image_id((int)b->gl);
    if (nk_widget_is_hovered(ed.nk)) Ed_Tooltip(b->text);
    bool const hit = nk_button_image_styled(ed.nk, &ed_pal_button, img);
    if (chosen) Ed_ChromeMark(r);
    return hit;
}

/* Whether a palette button is the chosen one: a brush (a height brush, a ground tile, a [MiscBrushes] one, a cliff
 * brush), the cliff type, the shape, the size. */
static bool Ed_PalChosen(edPalSection_t p, uint32_t i) {
    switch (p) {
    case PAL_HEIGHT: return ed.brush.tool == (int32_t)i;
    case PAL_CLIFF: return ed.brush.tool == (int32_t)ed.pal[p].rows[i].value;
    case PAL_CLIFFTYPE: return ed.brush.cliff == i;
    case PAL_TEXTURE:
        return Ed_MiscRow(i) ? ed.brush.tool == (int32_t)ed.pal[p].rows[i].value
                             : ed.brush.tool == BRUSH_TILE && ed.brush.ground == i;
    case PAL_SHAPE: return ed.brush.shape == i;
    default: return ed.brush.size == i;
    }
}

/* Ctrl+K arms a brush even if it is already selected. Clicking the selected palette button toggles it off. */
static void Ed_PalChoose(edPalSection_t p, uint32_t i) {
    if (p == PAL_CLIFFTYPE) ed.brush.cliff = i;
    else if (p == PAL_SHAPE) ed.brush.shape = i;
    else if (p == PAL_SIZE_CIRCLE || p == PAL_SIZE_SQUARE) ed.brush.size = i;
    else {
        edBrush_t const tool = p == PAL_HEIGHT ? (edBrush_t)i
                             : p == PAL_CLIFF || Ed_MiscRow(i) ? (edBrush_t)ed.pal[p].rows[i].value : BRUSH_TILE;
        ed.brush.tool = (int32_t)tool, ed.brush.ground = i, ed.sel.index = -1;
    }
}

void Ed_SearchBrush(edPalSection_t p, uint32_t i) {
    Ed_CmdTerrain();
    Ed_PalChoose(p, i);
}

/* The section a palette row shows: the sizes are the chosen shape's. */
static edPalSection_t Ed_PalRow(uint32_t row) {
    edPalSection_t const p = ed_palette_rows[row].pal;
    return p == PAL_SIZE_CIRCLE ? PAL_SIZE_CIRCLE + ed.brush.shape : p;
}

/* The terrain palette at the window's right below the toolbar, with a map open: under each label its buttons
 * ButtonSize_Medium square, as many to a line as WorldEditData.txt's widest brush section has, so Apply Texture's tiles
 * and Apply Cliff's eight brushes take several lines. A brush (a height brush, a ground tile, Blight, Boundary, Remove
 * Boundary, a cliff brush) is chosen until it is clicked again (or Escape);
 * while none is, the pointer selects and drags. The Layer menu's Doodads and Units show the Doodad and Unit palettes
 * there instead, at least as wide. */
static float Ed_PalHeight(uint32_t cols) {
    struct nk_style_window const *s = &ed.nk->style.window;
    float const b = (float)ed.button, lab = (float)ed.lay[LAY_LABEL].height;
    float h = Ed_TitleH() + 2 * s->padding.y + 2 * s->border;
    FOR_LOOP(row, sizeof(ed_palette_rows) / sizeof(*ed_palette_rows)) {
        uint32_t const lines = MAX(1, (ed.pal[Ed_PalRow(row)].count + cols - 1) / cols);
        h += lab + lines * b + (lines + 1) * s->spacing.y;
    }
    return h;
}

static void Ed_Palette(void) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    float const b = (float)ed.button, lab = (float)ed.lay[LAY_LABEL].height;
    uint32_t const rows = sizeof(ed_palette_rows) / sizeof(*ed_palette_rows);
    uint32_t cols = 1;
    if (!ed.doc.open || !Ed_WorkspacePaletteActive()) return;
    FOR_LOOP(p, PAL_TEXTURE) cols = MAX(cols, ed.pal[p].count);
    float const w = cols * (b + s->spacing.x) + 2 * s->padding.x + 2 * s->border;
    if (edd.palette != PALETTE_TERRAIN) {
        ed_palettes[edd.palette](w);
        return;
    }
    struct nk_rect const r = Ed_WorkspacePaletteRect(w, Ed_PalHeight(cols));
    /* as many buttons to a line as the docked panel holds, a scrollbar's room kept, and at least the widest brush
     * section's: the grid reflows with the dock's width as a tile view does, instead of leaving the panel half empty */
    float const room = r.w - 2 * s->padding.x - 2 * s->border - s->scrollbar_size.x + s->spacing.x;
    cols = MAX(cols, (uint32_t)MAX(0.0f, room / (b + s->spacing.x)));
    float const h = Ed_PalHeight(cols);
    nk_flags const flags = NK_WINDOW_TITLE | (h > r.h ? (Ed_BarFlags() & ~NK_WINDOW_NO_SCROLLBAR) : Ed_BarFlags());
    if (nk_begin_titled(nk, "palette", Ed_Text(S_PALETTE_TERRAIN), r, flags)) {
        FOR_LOOP(row, rows) {
            edPalSection_t const p = Ed_PalRow(row);
            nk_layout_row_dynamic(nk, lab, 1);
            nk_label(nk, Ed_Text(ed_palette_rows[row].label), NK_TEXT_LEFT);
            nk_layout_row_static(nk, b, (int)b, (int)cols);
            FOR_LOOP(i, ed.pal[p].count) {
                bool const chosen = Ed_PalChosen(p, i);
                if (!Ed_PalButton(&ed.pal[p].rows[i], chosen)) continue;
                Ed_PalChoose(p, i);
                if (chosen && (p == PAL_HEIGHT || p == PAL_TEXTURE || p == PAL_CLIFF)) ed.brush.tool = -1;
            }
        }
    }
    nk_end(nk);
}

/* On the left the pointer's point, the tool and the selection (ed_status.c) in a fixed share of the bar, then what went
 * wrong last; the map, whether it changed, its doodads and units and whether it is a melee map (ed_melee.c) on the
 * right, as wide as its text. */
static void Ed_StatusBar(void) {
    struct nk_context *nk = ed.nk;
    edpTheme_t const *t = Edp_Theme();
    char doc[MAX_PATHLEN + 4 * ED_MAX_STRING + 32] = "", melee[2 * ED_MAX_STRING + 4], info[6 * ED_MAX_STRING];
    struct nk_rect const sr = Ed_WorkspaceDock()->rects.status;
    if (ed.doc.open) {
        edList_t const *doodads = Ed_List(LAYER_DOODADS), *units = Ed_List(LAYER_UNITS);
        Ed_MeleeStatus(melee, sizeof(melee));
        snprintf(doc, sizeof(doc), "%s%s   %s: %u   %s: %u   %s", ed.doc.path, Ed_Dirty() ? " *" : "", Ed_Text(S_DOODADS), doodads ? ARRAY_COUNT(doodads->recs) : 0, Ed_Text(S_UNITS), units ? ARRAY_COUNT(units->recs) : 0, melee);
    }
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->chrome));
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(8.0f, 3.0f));
    if (nk_begin(nk, "status", sr, Ed_BarFlags())) {
        struct nk_style_window const *s = &nk->style.window;
        float const all = (float)ed.window.width - 2 * s->padding.x - 2 * s->spacing.x;
        float const left = ed.doc.open ? ED_STATUS_INFO * all : 0, right = MIN(Ed_TextWidth(doc) + s->spacing.x, all - left);
        float const pill = Ed_AgentPillWidth(); /* "AI working..." while a bridge request runs (ed_agent.c) */
        Ed_StatusInfo(info, sizeof(info));
        nk_fill_rect(nk_window_get_canvas(nk), nk_rect(sr.x, sr.y, sr.w, 1.0f), 0.0f, t->border_subtle);
        nk_layout_row(nk, NK_STATIC, sr.h - 6.0f, 4, (float[]){ left, pill, all - left - pill - right - s->spacing.x, right });
        nk_label_colored(nk, info, NK_TEXT_LEFT, t->text_muted);
        Ed_AgentPill(nk);
        nk_label_colored(nk, Ed_ClipPasting() ? Ed_Text(S_PASTEMODE) : ed.status, NK_TEXT_LEFT, ed.status[0] ? t->warning : t->text);
        Ed_ChromeSaved(nk_widget_bounds(nk), doc);
        nk_label_colored(nk, doc, NK_TEXT_RIGHT, t->text_muted);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
}

/* A menu item's string as a dialog's title: World Editor's "Save Map As..." without its dots. */
cstring_t Ed_Title(edString_t s, char *out, size_t size) {
    size_t n = (size_t)snprintf(out, size, "%s", Ed_Text(s));
    for (n = MIN(n, size - 1); n && (out[n - 1] == '.' || out[n - 1] == ' '); n--) out[n - 1] = '\0';
    return out;
}

/* A dialog with a client area of w by h pixels, as WorldEditLayout.txt sizes it, in front, in the middle of the window
 * until its title bar is dragged (ed_dialog.c); Ed_Put places its parts from the client area's top left. False when it
 * is not shown this frame. */
bool Ed_DialogBegin(cstring_t id, cstring_t title, float w, float h) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window *s = &nk->style.window;
    struct nk_rect r;
    Ed_DialogPlace(id, w + 2 * s->border, h + Ed_TitleH() + 2 * s->border, &r);
    nk_style_push_vec2(nk, &s->padding, nk_vec2(0, 0));
    nk_style_push_vec2(nk, &s->spacing, nk_vec2(0, 0));
    nk_style_push_float(nk, &nk->style.button.rounding, 1.0f);
    nk_style_push_vec2(nk, &nk->style.button.padding, nk_vec2(2.0f, 0.0f));
    bool const shown = nk_begin_titled(nk, id, title, r, NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_NO_SCROLLBAR);
    nk_window_set_focus(nk, id);
    if (shown) nk_layout_space_begin(nk, NK_STATIC, h, INT_MAX);
    return shown;
}

void Ed_DialogEnd(bool shown) {
    if (shown) nk_layout_space_end(ed.nk);
    nk_end(ed.nk);
    nk_style_pop_vec2(ed.nk), nk_style_pop_float(ed.nk);
    nk_style_pop_vec2(ed.nk), nk_style_pop_vec2(ed.nk);
}

/* The next part of a dialog at x, y, w by h pixels. */
void Ed_Put(float x, float y, float w, float h) { nk_layout_space_push(ed.nk, nk_rect(x, y, w, h)); }

/* The buttons along a dialog's lower right, labels from left to right, as [OKCancelButtons] places them: Right_Pos
 * and Left_Pos count from the corner, and a third button goes as far again to the left. The one pressed, else -1.
 * Escape presses Cancel, or the only button of a dialog with one, as in a Windows dialog (ed_escape.c); a question
 * with Yes and No alone does not take it. Return presses the first button where that is OK or the last is Cancel, and
 * Tab walks the fields (ed_dialogkeys.c). */
int Ed_Buttons(float w, float h, edString_t const *labels, uint32_t count) {
    edLayout_t const *b = &ed.lay[LAY_BUTTONS];
    bool const enter = Ed_DialogKeys() && count && (labels[0] == S_OK || labels[count - 1] == S_CANCEL);
    int hit = enter ? 0 : -1;
    FOR_LOOP(i, count) {
        uint32_t const j = count - 1 - i;
        float const x = w - (float)b->right[0] - (float)j * (float)(b->left[0] - b->right[0]);
        Ed_Put(x, h - (float)(j ? b->left[1] : b->right[1]), (float)b->okc[0], (float)b->okc[1]);
        if (nk_button_label(ed.nk, Ed_Text(labels[i]))) hit = (int)i;
        if (hit < 0 && Ed_Escaped() && (labels[i] == S_CANCEL || count == 1)) hit = (int)i;
    }
    return hit;
}

/* The name field of Open and Save As at [StringDialog]'s Edit_Pos (lower by y), focused when the dialog opens; true
 * when Enter was pressed in it. Not in a frame with a mouse press, such as the menu click that opened the dialog:
 * Nuklear would hand the focus to where that press was, away from the field. */
bool Ed_NameField(float y) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    struct nk_mouse_button const *left = &ed.nk->input.mouse.buttons[NK_BUTTON_LEFT];
    if (ed.focus && !(left->clicked && left->down)) {
        /* The cursor starts after what the field suggests, so typing goes on after Open's folder (ed_folder.c):
         * nk_edit_focus makes the field active before it is drawn, which Nuklear's NK_EDIT_GOTO_END_ON_ACTIVATE
         * does not take for an activation, and the cursor stayed at 0. */
        struct nk_edit_state *e = &ed.nk->current->edit;
        nk_edit_focus(ed.nk, NK_EDIT_FIELD), ed.focus = false;
        e->cursor = e->sel_start = e->sel_end = nk_utf_len(ed.name, (int)strlen(ed.name));
    }
    Ed_Put((float)s->edit_pos[0], (float)s->edit_pos[1] + y, (float)s->edit_size[0], (float)s->edit_size[1]);
    return nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, ed.name, sizeof(ed.name), NULL) &
           NK_EDIT_COMMITED;
}

static bool Ed_Matches(cstring_t path, cstring_t filter) {
    for (cstring_t p = path; *p; p++) {
        size_t i = 0;
        while (filter[i] && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)filter[i])) i++;
        if (!filter[i]) return true;
    }
    return !*filter;
}

static void Ed_OpenMap(cstring_t path) {
    snprintf(ed.pending, sizeof(ed.pending), "%s", path);
    Ed_FolderRemember(ED_FOLDER_OPEN, path);
    ed.dialog = DLG_NONE;
    Ed_Ask(AFTER_OPEN);
}

/* Open: [StringDialog] with its message, the filter, above a field that filters the maps the game can start and is
 * also the path OK opens; the list below it picks a map (a double click opens it), then OK and Cancel. */
static void Ed_OpenDialog(void) {
    struct nk_context *nk = ed.nk;
    edLayout_t const *s = &ed.lay[LAY_STRING];
    float const w = (float)s->dlg[0], gap = (float)s->msg_pos[1];
    float const top = (float)(s->edit_pos[1] + s->msg_inc + s->edit_size[1]) + gap;
    float const h = (float)(s->dlg[1] + s->msg_inc) + ED_LIST_H + gap;
    char title[ED_MAX_STRING];
    if (ed.focus) Ed_RecentOrder(ed.maps, ed.num_maps); /* the dialog has just opened: its list as ed_recent.c orders it */
    bool const shown = Ed_DialogBegin("open", Ed_Title(S_MENU_OPEN, title, sizeof(title)), w, h);
    if (shown) {
        Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], (float)s->msg_size[0], (float)s->msg_size[1]);
        nk_label(nk, Ed_Text(S_FILTER), NK_TEXT_LEFT);
        Ed_OpenListKeys(ed.name);
        bool open = Ed_NameField((float)s->msg_inc);
        Ed_Put((float)s->edit_pos[0], top, (float)s->edit_size[0], ED_LIST_H);
        if (nk_group_begin(nk, "maps", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(nk, (float)ed.lay[LAY_LABEL].height, 1);
            FOR_LOOP(i, ed.num_maps) {
                if (!Ed_Matches(ed.maps[i], ed.name)) continue;
                bool const exact = !strcasecmp(ed.maps[i], ed.name), sel = Ed_OpenListRow(ed.maps[i], exact);
                open |= exact && nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, nk_widget_bounds(nk));
                if (nk_select_label(nk, ed.maps[i], NK_TEXT_LEFT, sel) != sel && !exact)
                    snprintf(ed.name, sizeof(ed.name), "%s", ed.maps[i]);
            }
            nk_group_end(nk);
            Ed_OpenListEnd("maps", ED_LIST_H);
        }
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        cstring_t const pick = Ed_OpenListPick(ed.name); /* the chosen row, not the filter's text (ed_openlist.c) */
        if (hit == 1) ed.dialog = DLG_NONE;
        if ((open || hit == 0) && pick[0]) Ed_OpenMap(pick);
    }
    Ed_DialogEnd(shown);
}

void Ed_SaveAsNow(void) {
    if (!Ed_SaveAs(ed.name)) return;
    Ed_FolderRemember(ED_FOLDER_SAVE, ed.name);
    ed.dialog = DLG_NONE;
    if (ed.after != AFTER_NONE) Ed_Finish();
}

/* Save As: [StringDialog] without a message, the map path below Maps in the user's own folder, then OK and Cancel. OK
 * on the name of a file that exists asks before it replaces it (ed_overwrite.c). */
static void Ed_SaveAsDialog(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    char title[ED_MAX_STRING];
    bool const shown = Ed_DialogBegin("saveas", Ed_Title(S_MENU_SAVEAS, title, sizeof(title)), (float)s->dlg[0],
                                      (float)s->dlg[1]);
    if (shown) {
        bool const enter = Ed_NameField(0);
        int const hit = Ed_Buttons((float)s->dlg[0], (float)s->dlg[1], (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 1) ed.dialog = DLG_NONE, ed.after = AFTER_NONE;
        if ((enter || hit == 0) && !Ed_OverwriteAsk(ed.name)) Ed_SaveAsNow();
    }
    Ed_DialogEnd(shown);
}

/* World Editor's question before Open or Exit leaves a changed map, titled with its name: Yes saves (then goes on),
 * No goes on, Cancel stays. As wide as [StringDialog], or as its message needs. */
static void Ed_DiscardDialog(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    char msg[ED_MAX_STRING + MAX_PATHLEN + 2];
    snprintf(msg, sizeof(msg), "%s %s?", Ed_Text(S_SAVECHANGES), ed.doc.path);
    float const w = MAX((float)s->dlg[0], Ed_TextWidth(msg) + 2 * (float)s->msg_pos[0]);
    bool const shown = Ed_DialogBegin("ask", Ed_Text(S_APPNAME), w, (float)s->dlg[1]);
    if (shown) {
        Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], w - 2 * (float)s->msg_pos[0], (float)s->msg_size[1]);
        nk_label(ed.nk, msg, NK_TEXT_LEFT);
        int const hit = Ed_Buttons(w, (float)s->dlg[1], (edString_t[]){ S_YES, S_NO, S_CANCEL }, 3);
        if (hit == 0 && !ed.doc.disk[0]) Ed_CmdSaveAs();
        else if (hit == 0 && Ed_Save()) Ed_Finish();
        else if (hit == 1) Ed_Finish();
        else if (hit == 2) ed.dialog = DLG_NONE, ed.after = AFTER_NONE;
    }
    Ed_DialogEnd(shown);
}

void Ed_UIFrame(void) {
    Ed_FilterBeginFrame();
    Ed_DialogKeysFrame();
    Ed_WorkspaceDrawChrome();
    Ed_Toolbar();
    Ed_WorkspaceDrawDocks();
    Ed_StartFrame(); /* the centre while no map is open (ed_start.c) */
    Ed_TestMapFrame(); /* the options' pop-over, over the docks it hangs across */
    Ed_MeleeFrame(); /* the melee toast goes once the map moved on from its edit (ed_meleetoast.c) */
    Ed_Palette();
    Ed_MiniWindow();
    Ed_MenuBar();
    Ed_ObjFrame();
    Ed_ImportFrame(), Ed_SoundFrame();
    Ed_ScriptFrame();
    Ed_StatusBar();
    if (ed.dialog == DLG_OPEN) Ed_OpenDialog();
    else if (ed.dialog == DLG_SAVE_AS) Ed_SaveAsDialog();
    else if (ed.dialog == DLG_OVERWRITE) Ed_OverwriteFrame();
    else if (ed.dialog == DLG_DISCARD) Ed_DiscardDialog();
    else if (ed.dialog == DLG_MAPPROPS) Ed_PropsFrame();
    else if (ed.dialog == DLG_NEWMAP) Ed_NewMapFrame();
    else if (ed.dialog == DLG_OBJECT) Ed_ObjDialogFrame();
    else if (ed.dialog == DLG_MISC) Ed_MiscFrame();
    else if (ed.dialog < DLG_TILESET) Ed_ObjectFrame();
    else if (ed.dialog == DLG_SCENARIO) Ed_ScenFrame();
    else if (ed.dialog == DLG_TABLES) Ed_TablesFrame();
    else if (ed.dialog == DLG_PREFS) Ed_PrefsFrame(); /* File > Preferences... (ed_prefs.c) */
    else if (ed.dialog == DLG_MELEE) Ed_MeleeWhyFrame(); /* the melee toast's What changes? (ed_meleetoast.c) */
    else if (ed.dialog == DLG_OBJPROPS) Ed_ObjPropsFrame();
    else if (ed.dialog == DLG_MODULE) ed.dialog = Ed_ImportDialog() || Ed_SoundDialog() ? ed.dialog : DLG_NONE;
    else if (ed.dialog >= DLG_SCRIPT_ERRORS) Ed_ScriptDialog();
    else if (ed.dialog >= DLG_TILESET) Ed_TilesetFrame();
    Ed_WorkspaceDrawOverlays();
    Ed_EscapeFrame();
}
