/*
 * ed_we.c - World Editor's own data files in the player's archives, which make the shell look and work like World
 * Editor the way the game's UI comes from FDF (docs/editor.md): UI\WorldEditStrings.txt for every menu item, button,
 * label, message and most objects' names (and UI\WorldEditGameStrings.txt for those the game shows too, the tilesets'
 * and the destructables' names), UI\WorldEditLayout.txt for where a dialog puts its parts, UI\WorldEditData.txt for
 * the terrain palette's brushes, their icons, the palette's button size and colours, how often a painted vertex takes
 * each cell of its tile, the Smooth brush's weights, the base tilesets, the Doodad palette's categories and the start
 * location's icon, and
 * TerrainArt\Terrain.slk and CliffTypes.slk for each ground tile's and cliff type's name, texture and counterparts.
 * The edition's archives decide which copy is read: War3Local.mpq's in Reign of Chaos; in The Frozen Throne
 * War3xLocal.mpq's, which replaces War3x.mpq's whole. A missing file, section or key is logged; a missing string
 * shows its key.
 */
#include "ed_brushsize.h"
#include "ed_prefs.h"
#include "ed_doodad.h"
#include "ed_doodadset.h"
#include "ed_gamecam.h"
#include "ed_viewsel.h"
#include "ed_grid.h"
#include "ed_pathview.h"
#include "ed_tools.h"
#include "ed_miniwin.h"
#include "ed_objprops.h"
#include "ed_names.h"
#include "ed_camps.h"
#include "ed_props.h"
#include "ed_region.h"
#include "ed_scen.h"
#include "ed_tables.h"
#include "ed_unit.h"
#include "ed_models.h"
#include "ed_newmap.h"
#include "ed_melee.h"
#include "ed_nudge.h"
#include "ed_variation.h"
#include "ed_ghost.h"
#include "ed_misc.h"
#include "ed_status.h"
#include "ed_object.h"
#include "ed_object_pick.h"
#include "ed_import.h"
#include "ed_sound.h"
#include "ed_testmap.h"
#include "common/stb_slk.h"

#define ED_STRING_DEPTH 4 // keys followed from one key; a value may name another key
                          // (WESTRING_DTYPE_TERRAIN=WESTRING_TERRAIN)
#define ED_SECTION_KEYS 7 // keys checked in one section, with the list's NULL end
#define ED_ROW_KEY 12     // bytes; a palette row's key, its number in decimal ("0" ... "7"), or a cell id ("00")

static cstring_t const ed_string_keys[S_COUNT] = {
    [S_APPNAME] = "WESTRING_APPNAME",
    [S_MENU_FILE] = "WESTRING_MENU_FILE",
    [S_MENU_EDIT] = "WESTRING_MENU_EDIT",
    [S_MENU_VIEW] = "WESTRING_MENU_VIEW",
    [S_MENU_NEW] = "WESTRING_MENU_NEW",
    [S_MENU_EDITPREFS] = "WESTRING_MENU_EDITPREFS",
    [S_MENU_OPEN] = "WESTRING_MENU_OPEN",
    [S_MENU_SAVE] = "WESTRING_MENU_SAVE",
    [S_MENU_SAVEAS] = "WESTRING_MENU_SAVEAS",
    [S_MENU_TESTMAP] = "WESTRING_MENU_TESTMAP",
    [S_MENU_EXIT] = "WESTRING_MENU_EXIT",
    [S_MENU_UNDO] = "WESTRING_MENU_UNDO",
    [S_MENU_REDO] = "WESTRING_MENU_REDO",
    [S_MENU_CLEAR] = "WESTRING_MENU_CLEAR",
    [S_MENU_VIEWSELECTION] = "WESTRING_MENU_VIEWSELECTION",
    [S_HOTKEY_HOME] = "WESTRING_HOTKEY_HOME",
    [S_UNDO_TRANSLATE_DOODAD] = "WESTRING_UNDO_TRANSLATE_DOODAD",
    [S_UNDO_TRANSLATE_UNIT] = "WESTRING_UNDO_TRANSLATE_UNIT",
    [S_UNDO_DELETE_DOODAD] = "WESTRING_UNDO_DELETE_DOODAD",
    [S_UNDO_DELETE_UNIT] = "WESTRING_UNDO_DELETE_UNIT",
    [S_MENU_DOODADS] = "WESTRING_MENU_DOODADS",
    [S_MENU_UNITS] = "WESTRING_MENU_UNITS",
    [S_MENU_PATHING] = "WESTRING_MENU_PATHING",
    [S_MENU_REGIONS] = "WESTRING_MENU_REGIONS",
    [S_TOOLBAR_NEW] = "WESTRING_TOOLBAR_NEW",
    [S_TOOLBAR_OPEN] = "WESTRING_TOOLBAR_OPEN",
    [S_TOOLBAR_SAVE] = "WESTRING_TOOLBAR_SAVE",
    [S_TOOLBAR_UNDO] = "WESTRING_TOOLBAR_UNDO",
    [S_TOOLBAR_REDO] = "WESTRING_TOOLBAR_REDO",
    [S_TOOLBAR_TESTMAP] = "WESTRING_TOOLBAR_TESTMAP",
    [S_OK] = "WESTRING_OK",
    [S_CANCEL] = "WESTRING_CANCEL",
    [S_YES] = "WESTRING_YES",
    [S_NO] = "WESTRING_NO",
    [S_FILTER] = "WESTRING_FILTER",
    [S_SAVECHANGES] = "WESTRING_SAVECHANGES",
    [S_DOODADS] = "WESTRING_DOODADS",
    [S_UNITS] = "WESTRING_UNITS",
    [S_HOTKEY_CTRL] = "WESTRING_HOTKEY_MOD_CONTROL",
    [S_HOTKEY_DELETE] = "WESTRING_HOTKEY_DELETE",
    [S_ERROR_CANTOPEN] = "WESTRING_ERROR_CANTOPEN",
    [S_ERROR_CANTLOAD] = "WESTRING_ERROR_CANTLOAD",
    [S_ERROR_CANTSAVE] = "WESTRING_ERROR_CANTSAVE",
    [S_ERROR_CANTEXECUTE] = "WESTRING_ERROR_CANTEXECUTE",
    [S_ERROR_SYSTEM] = "WESTRING_ERROR_SYSTEMERROR",
    [S_PALETTE_TERRAIN] = "WESTRING_PALETTE_TERRAIN",
    [S_BRUSH_HEIGHT] = "WESTRING_BRUSH_HEIGHT",
    [S_BRUSHSIZE] = "WESTRING_BRUSHSIZE",
    [S_BRUSHSHAPE] = "WESTRING_BRUSHSHAPE",
    [S_UNDO_TERRAIN_BRUSH] = "WESTRING_UNDO_TERRAIN_BRUSH",
    [S_BRUSH_TEXTURE] = "WESTRING_BRUSH_TEXTURE",
    [S_BRUSH_CLIFF] = "WESTRING_BRUSH_CLIFF",
    [S_BRUSH_CLIFFTYPE] = "WESTRING_BRUSH_CLIFFTYPE",
    [S_MENU_ADVANCED] = "WESTRING_MENU_ADVANCED",
    [S_MENU_MODTILESET] = "WESTRING_MENU_MODTILESET",
    [S_MENU_REPLACETILES] = "WESTRING_MENU_REPLACETILES",
    [S_MENU_REPLACECLIFFTYPE] = "WESTRING_MENU_REPLACECLIFFTYPE",
    [S_MENU_RESETTEXVAR] = "WESTRING_MENU_RESETTEXVAR",
    [S_MODIFYTEXTURES] = "WESTRING_MODIFYTEXTURES",
    [S_MODTEX_BASETILESET] = "WESTRING_MODTEX_BASETILESET",
    [S_MODTEX_SHIFTLEFT] = "WESTRING_MODTEX_SHIFTLEFT",
    [S_MODTEX_SHIFTRIGHT] = "WESTRING_MODTEX_SHIFTRIGHT",
    [S_MODTEX_REMOVETILE] = "WESTRING_MODTEX_REMOVETILE",
    [S_MODTEX_SPACEUSED] = "WESTRING_MODTEX_SPACEUSED",
    [S_MODTEX_SPACELEFT] = "WESTRING_MODTEX_SPACELEFT",
    [S_MODTEX_CLIFFNOTE] = "WESTRING_MODTEX_CLIFFNOTE",
    [S_MODTEX_USECUSTOM] = "WESTRING_MODTEX_USECUSTOM",
    [S_MODTEX_ADDITIONALTEX] = "WESTRING_MODTEX_ADDITIONALTEX",
    [S_MODTEX_ADDTILE] = "WESTRING_MODTEX_ADDTILE",
    [S_MODTEX_REPLACETILE] = "WESTRING_MODTEX_REPLACETILE",
    [S_WARNING_REVERTINGTILESET] = "WESTRING_WARNING_REVERTINGTILESET",
    [S_REPLACE_TILES] = "WESTRING_REPLACE_TILES",
    [S_REPLACE_TILES_OLD] = "WESTRING_REPLACE_TILES_OLD",
    [S_REPLACE_TILES_NEW] = "WESTRING_REPLACE_TILES_NEW",
    [S_REPLACE_TILES_SWAP] = "WESTRING_REPLACE_TILES_SWAP",
    [S_REPLACE_CLIFFTYPE] = "WESTRING_REPLACE_CLIFFTYPE",
    [S_REPLACE_CLIFFTYPE_OLD] = "WESTRING_REPLACE_CLIFFTYPE_OLD",
    [S_REPLACE_CLIFFTYPE_NEW] = "WESTRING_REPLACE_CLIFFTYPE_NEW",
    [S_REPLACE_CLIFFTYPE_SWAP] = "WESTRING_REPLACE_CLIFFTYPE_SWAP",
    [S_UNDO_MODIFY_TILESET] = "WESTRING_UNDO_MODIFY_TILESET",
    [S_UNDO_REPLACE_TILES] = "WESTRING_UNDO_REPLACE_TILES",
    [S_UNDO_REPLACE_CLIFFTYPE] = "WESTRING_UNDO_REPLACE_CLIFFTYPE",
    [S_MENU_LAYER] = "WESTRING_MENU_LAYER",
    [S_MENU_TERRAIN] = "WESTRING_MENU_TERRAIN",
    [S_PALETTE_DOODADS] = "WESTRING_PALETTE_DOODADS",
    [S_UNDO_ADD_DOODAD] = "WESTRING_UNDO_ADD_DOODAD",
    [S_MENU_SCENARIO] = "WESTRING_MENU_SCENARIO",
    [S_MAPPROPS] = "WESTRING_MAPPROPS",
    [S_MENU_MAPDESCRIPTION] = "WESTRING_MENU_MAPDESCRIPTION",
    [S_MENU_MAPOPTIONS] = "WESTRING_MENU_MAPOPTIONS",
    [S_MENU_MAPSIZE] = "WESTRING_MENU_MAPSIZE",
    [S_MENU_LOADSCREEN] = "WESTRING_MENU_LOADSCREEN",
    [S_MENU_PROLOGUE] = "WESTRING_MENU_PROLOGUE",
    [S_SCENARIOPROPS] = "WESTRING_SCENARIOPROPS",
    [S_MENU_PLAYERPROPS] = "WESTRING_MENU_PLAYERPROPS",
    [S_MENU_FORCEPROPS] = "WESTRING_MENU_FORCEPROPS",
    [S_MENU_ALLYPRIPROPS] = "WESTRING_MENU_ALLYPRIPROPS",
    [S_MENU_TECHPROPS] = "WESTRING_MENU_TECHPROPS",
    [S_MENU_ABILITIES] = "WESTRING_MENU_ABILITIES",
    [S_MENU_UPGRADEPROPS] = "WESTRING_MENU_UPGRADEPROPS",
    [S_CUSTOMSCRIPT] = "WESTRING_CUSTOMSCRIPT",
    [S_MENU_OBJECTEDITOR] = "WESTRING_MENU_OBJECTEDITOR",
    [S_WARNING_OVERWRITEFILE] = "WESTRING_WARNING_OVERWRITEFILE",
    [S_MENU_MODULE_SOUND] = "WESTRING_MENU_MODULE_SOUND",
    [S_MENU_IMPORTMANAGER] = "WESTRING_MENU_IMPORTMANAGER",
    [S_MENU_SELECTALL] = "WESTRING_MENU_SELECTALL",
    [S_MENU_RANDOMGROUPS] = "WESTRING_MENU_RANDOMGROUPS",
    [S_MENU_ITEMTABLES] = "WESTRING_MENU_ITEMTABLES",
    [S_RANDOMGROUPS] = "WESTRING_RANDOMGROUPS",
    [S_ITEMTABLES] = "WESTRING_ITEMTABLES",
    [S_MENU_CUT] = "WESTRING_MENU_CUT",
    [S_MENU_COPY] = "WESTRING_MENU_COPY",
    [S_MENU_PASTE] = "WESTRING_MENU_PASTE",
    [S_MENU_PASTE_FLIPH] = "WESTRING_MENU_PASTE_FLIPH",
    [S_MENU_PASTE_FLIPV] = "WESTRING_MENU_PASTE_FLIPV",
    [S_MENU_PASTE_ROTCW] = "WESTRING_MENU_PASTE_ROTCW",
    [S_MENU_PASTE_ROTCCW] = "WESTRING_MENU_PASTE_ROTCCW",
    [S_TOOLBAR_CUT] = "WESTRING_TOOLBAR_CUT",
    [S_TOOLBAR_COPY] = "WESTRING_TOOLBAR_COPY",
    [S_TOOLBAR_PASTE] = "WESTRING_TOOLBAR_PASTE",
    [S_UNDO_PASTE_DOODAD] = "WESTRING_UNDO_PASTE_DOODAD",
    [S_UNDO_PASTE_UNIT] = "WESTRING_UNDO_PASTE_UNIT",
    [S_UNDO_PASTE_TERRAIN] = "WESTRING_UNDO_PASTE_TERRAIN",
    [S_PASTEMODE] = "WESTRING_PASTEMODE",
    [S_MENU_GAMECONSTANTS] = "WESTRING_MENU_GAMECONSTANTS",
    [S_MENU_GAMEINTERFACE] = "WESTRING_MENU_GAMEINTERFACE",
    [S_MISCDATA] = "WESTRING_MISCDATADLG_TITLE",
    [S_SKINDATA] = "WESTRING_SKINDATADLG_TITLE",
    [S_UNDO_TERRAIN_FLIP] = "WESTRING_UNDO_TERRAIN_FLIP",
    [S_UNDO_TERRAIN_ROTATE] = "WESTRING_UNDO_TERRAIN_ROTATE",
    [S_PALETTE_UNITS] = "WESTRING_PALETTE_UNITS",
    [S_UNDO_ADD_UNIT] = "WESTRING_UNDO_ADD_UNIT",
    [S_MENU_CAMERAS] = "WESTRING_MENU_CAMERAS",
    [S_PALETTE_REGIONS] = "WESTRING_PALETTE_REGIONS",
    [S_PALETTE_CAMERAS] = "WESTRING_PALETTE_CAMERAS",
    [S_UNDO_ADD_REGION] = "WESTRING_UNDO_ADD_REGION",
    [S_UNDO_DELETE_REGION] = "WESTRING_UNDO_DELETE_REGION",
    [S_UNDO_MODIFY_REGION] = "WESTRING_UNDO_MODIFY_REGION",
    [S_UNDO_ADD_CAMERA] = "WESTRING_UNDO_ADD_CAMERA",
    [S_UNDO_DELETE_CAMERA] = "WESTRING_UNDO_DELETE_CAMERA",
    [S_UNDO_MODIFY_CAMERA] = "WESTRING_UNDO_MODIFY_CAMERA",
    [S_MENU_EDITPROPS] = "WESTRING_MENU_EDITPROPS",
    [S_UNDO_MODIFY_DOODAD] = "WESTRING_UNDO_MODIFY_DOODAD",
    [S_UNDO_MODIFY_UNIT] = "WESTRING_UNDO_MODIFY_UNIT",
    [S_MENU_MODULE] = "WESTRING_MENU_MODULE",
    [S_MENU_MODULE_SCRIPTS] = "WESTRING_MENU_MODULE_SCRIPTS",
    [S_MENU_CLOSEMODULE] = "WESTRING_MENU_CLOSEMODULE",
    [S_MENU_VALIDATE] = "WESTRING_MENU_VALIDATE_MAP_TRIGGERS",
    [S_UNDO_MODIFY_TRIGGER] = "WESTRING_UNDO_MODIFY_TRIGGER",
    [S_ERROR_TESTABORTED] = "WESTRING_ERROR_TESTABORTED_SCRIPTERRS",
};

/* The Doodad palette's categories in UI\WorldEditData.txt, by the table whose category column names their letters. */
static cstring_t const ed_category_sections[W3_PLACE_TABLES] = {
    [W3_PLACE_DOODADS] = "DoodadCategories",
    [W3_PLACE_DESTRUCTS] = "DestructibleCategories",
};

/* The terrain palette's sections of UI\WorldEditData.txt; their rows are "WESTRING_KEY,icon" from 0 up. Apply Texture
 * and Cliff Type have none: the open map's tiles make them (ed_ui.c's Ed_PaletteOpen). */
static cstring_t const ed_palette_sections[PAL_COUNT] = {
    [PAL_HEIGHT] = "HeightBrushes",
    [PAL_SHAPE] = "BrushShapes",
    [PAL_SIZE_CIRCLE] = "BrushSizes00",
    [PAL_SIZE_SQUARE] = "BrushSizes01",
    [PAL_CLIFF] = "CliffBrushes",
    [PAL_REGION] = "RegionBrushes",
};

/* The [MiscBrushes] rows the palette shows and the brush each is: Apply Texture's after the map's tiles (Blight,
 * Nothing as Boundary, Unnothing as Remove Boundary), Apply Cliff's after [CliffBrushes]' rows (from BRUSH_DEC_TWO). */
static struct {
    cstring_t key;
    edBrush_t brush;
} const ed_misc[] = {
    { "Blight", BRUSH_BLIGHT },
    { "Nothing", BRUSH_BOUNDARY },
    { "Unnothing", BRUSH_UNBOUNDARY },
    { "DeepWater", BRUSH_DEEP_WATER },
    { "ShallowWater", BRUSH_SHALLOW_WATER },
    { "Ramp", BRUSH_RAMP },
};

/* A TerrainArt\Terrain.slk row as Apply Texture and Modify Tileset show it: the tile's name key, its texture
 * (dir\file) and its counterparts in the other tilesets (convertTo, "Fdrt,Wdrt,..."). */
typedef struct {
    uint32_t id;
    char *dir, *file, *name, *convert;
} edTileRow_t;

static slkField_t const ed_tile_schema[] = {
    { "", offsetof(edTileRow_t, id), STB_SLK_FOURCC },
    { "dir", offsetof(edTileRow_t, dir), STB_SLK_STR },
    { "file", offsetof(edTileRow_t, file), STB_SLK_STR },
    { "name", offsetof(edTileRow_t, name), STB_SLK_STR },
    { "convertTo", offsetof(edTileRow_t, convert), STB_SLK_STR },
    { NULL, 0, 0 },
};

/* A TerrainArt\CliffTypes.slk row as Cliff Type shows it: the cliff's name key and the ground tile it lays. */
typedef struct {
    uint32_t id, ground;
    char *name;
} edCliffRow_t;

static slkField_t const ed_cliff_schema[] = {
    { "", offsetof(edCliffRow_t, id), STB_SLK_FOURCC },
    { "groundTile", offsetof(edCliffRow_t, ground), STB_SLK_FOURCC },
    { "name", offsetof(edCliffRow_t, name), STB_SLK_STR },
    { NULL, 0, 0 },
};

/* [WorldEditMisc]'s Smooth brush weights, normal then reverse (Shift): "w1,w2". */
static cstring_t const ed_smooth_keys[2] = { "SmoothBrushWeightsNormal", "SmoothBrushWeightsReverse" };

/* The WorldEditLayout.txt keys the shell reads, one row per section; "x,y" pairs are two list elements. */
static slkField_t const ed_layout_schema[] = {
    { "", offsetof(edLayout_t, name), STB_SLK_STR },
    { "Dlg_Size", offsetof(edLayout_t, dlg[0]), STB_SLK_INT, .list = 1 },
    { "Dlg_Size", offsetof(edLayout_t, dlg[1]), STB_SLK_INT, .list = 2 },
    { "Msg_Pos", offsetof(edLayout_t, msg_pos[0]), STB_SLK_INT, .list = 1 },
    { "Msg_Pos", offsetof(edLayout_t, msg_pos[1]), STB_SLK_INT, .list = 2 },
    { "Msg_Size", offsetof(edLayout_t, msg_size[0]), STB_SLK_INT, .list = 1 },
    { "Msg_Size", offsetof(edLayout_t, msg_size[1]), STB_SLK_INT, .list = 2 },
    { "Edit_Pos", offsetof(edLayout_t, edit_pos[0]), STB_SLK_INT, .list = 1 },
    { "Edit_Pos", offsetof(edLayout_t, edit_pos[1]), STB_SLK_INT, .list = 2 },
    { "Edit_Size", offsetof(edLayout_t, edit_size[0]), STB_SLK_INT, .list = 1 },
    { "Edit_Size", offsetof(edLayout_t, edit_size[1]), STB_SLK_INT, .list = 2 },
    { "MsgIncrement", offsetof(edLayout_t, msg_inc), STB_SLK_INT },
    { "OKC_Size", offsetof(edLayout_t, okc[0]), STB_SLK_INT, .list = 1 },
    { "OKC_Size", offsetof(edLayout_t, okc[1]), STB_SLK_INT, .list = 2 },
    { "Left_Pos", offsetof(edLayout_t, left[0]), STB_SLK_INT, .list = 1 },
    { "Left_Pos", offsetof(edLayout_t, left[1]), STB_SLK_INT, .list = 2 },
    { "Right_Pos", offsetof(edLayout_t, right[0]), STB_SLK_INT, .list = 1 },
    { "Right_Pos", offsetof(edLayout_t, right[1]), STB_SLK_INT, .list = 2 },
    { "Height", offsetof(edLayout_t, height), STB_SLK_INT },
    { "MenuRowH", offsetof(edLayout_t, row), STB_SLK_INT },
    { "MenuDivW", offsetof(edLayout_t, div), STB_SLK_INT },
    { NULL, 0, 0 },
};

/* The tileset dialogs' parts: each a section of UI\WorldEditLayout.txt and the key that _Pos and _Size follow. */
static struct {
    cstring_t section, key;
} const ed_parts[PART_COUNT] = {
    [PART_TS_DLG] = { "TilesetDialog", "Dlg" },
    [PART_TS_DLG_NOEXTRA] = { "TilesetDialog", "DlgNoExtra" },
    [PART_TS_BASE_BORDER] = { "TilesetDialog", "BaseBorder" },
    [PART_TS_BASE_LABEL] = { "TilesetDialog", "BaseLabel" },
    [PART_TS_BASE_MENU] = { "TilesetDialog", "BaseMenu" },
    [PART_TS_BASE_BUTTONS] = { "TilesetDialog", "BasePalButtons" },
    [PART_TS_BASE_TITLE] = { "TilesetDialog", "BasePalTitle" },
    [PART_TS_BASE_PAL] = { "TilesetDialog", "BasePal" },
    [PART_TS_SHIFT_LEFT] = { "TilesetDialog", "ShiftLeft" },
    [PART_TS_SHIFT_RIGHT] = { "TilesetDialog", "ShiftRight" },
    [PART_TS_REMOVE] = { "TilesetDialog", "Remove" },
    [PART_TS_USED_LABEL] = { "TilesetDialog", "SpaceUsedLabel" },
    [PART_TS_LEFT_LABEL] = { "TilesetDialog", "SpaceLeftLabel" },
    [PART_TS_USED_TEXT] = { "TilesetDialog", "SpaceUsedText" },
    [PART_TS_LEFT_TEXT] = { "TilesetDialog", "SpaceLeftText" },
    [PART_TS_CLIFF_NOTE] = { "TilesetDialog", "CliffNote" },
    [PART_TS_USE_CUSTOM] = { "TilesetDialog", "UseCustom" },
    [PART_TS_EXTRA_BORDER] = { "TilesetDialog", "ExtraBorder" },
    [PART_TS_EXTRA_LABEL] = { "TilesetDialog", "ExtraLabel" },
    [PART_TS_EXTRA_BUTTONS] = { "TilesetDialog", "ExtraPalButtons" },
    [PART_TS_EXTRA_TITLE] = { "TilesetDialog", "ExtraPalTitle" },
    [PART_TS_EXTRA_PAL] = { "TilesetDialog", "ExtraPal" },
    [PART_TS_ADD] = { "TilesetDialog", "AddButton" },
    [PART_TS_REPLACE] = { "TilesetDialog", "ReplaceButton" },
    [PART_RT_DLG] = { "ReplaceTilesDialog", "Dlg" },
    [PART_RT_OLD_LABEL] = { "ReplaceTilesDialog", "OldTileLabel" },
    [PART_RT_OLD_MENU] = { "ReplaceTilesDialog", "OldTileMenu" },
    [PART_RT_NEW_LABEL] = { "ReplaceTilesDialog", "NewTileLabel" },
    [PART_RT_NEW_MENU] = { "ReplaceTilesDialog", "NewTileMenu" },
    [PART_RT_SWAP] = { "ReplaceTilesDialog", "SwapCheck" },
    [PART_RC_DLG] = { "ReplaceCliffTypeDialog", "Dlg" },
    [PART_RC_OLD_LABEL] = { "ReplaceCliffTypeDialog", "OldTypeLabel" },
    [PART_RC_OLD_MENU] = { "ReplaceCliffTypeDialog", "OldTypeMenu" },
    [PART_RC_NEW_LABEL] = { "ReplaceCliffTypeDialog", "NewTypeLabel" },
    [PART_RC_NEW_MENU] = { "ReplaceCliffTypeDialog", "NewTypeMenu" },
    [PART_RC_SWAP] = { "ReplaceCliffTypeDialog", "SwapCheck" },
    [PART_UP_RACE] = { "UnitItemPalette", "RaceMenu" },
    [PART_UP_CAMPAIGN] = { "UnitItemPalette", "CampaignMenu" },
    [PART_UP_LEVEL] = { "UnitItemPalette", "LevelMenu" },
    [PART_UP_CLASS] = { "UnitItemPalette", "ClassMenu" },
    [PART_OE_DLG] = { "ObjectEditor", "Dlg" },
    [PART_OE_TABS] = { "ObjectEditor", "Tabs" },
    [PART_OE_RESET] = { "ObjectEditor", "Reset" },
    [PART_OE_PANE] = { "ObjectEditor", "Pane" },
    [PART_NO_DLG] = { "NewObjectDialog", "Dlg" },
    [PART_NO_NAME_LABEL] = { "NewObjectDialog", "NameLabel" },
    [PART_NO_NAME] = { "NewObjectDialog", "NameEdit" },
    [PART_NO_PAL_LABEL] = { "NewObjectDialog", "PalLabel" },
    [PART_NO_PAL] = { "NewObjectDialog", "Pal" },
    [PART_FD_DLG] = { "FindDialog", "Dlg" },
    [PART_FD_LABEL] = { "FindDialog", "TextLabel" },
    [PART_FD_EDIT] = { "FindDialog", "TextEdit" },
    [PART_FD_CASE] = { "FindDialog", "CaseSensCheck" },
};

/* The sections the shell needs and the keys it reads from each. */
static struct {
    cstring_t name;
    cstring_t keys[ED_SECTION_KEYS];
} const ed_sections[LAY_COUNT] = {
    [LAY_BUTTONS] = { "OKCancelButtons", { "OKC_Size", "Left_Pos", "Right_Pos" } },
    [LAY_LABEL] = { "StandardLabel", { "Height" } },
    [LAY_STRING] = { "StringDialog", { "Dlg_Size", "Msg_Pos", "Msg_Size", "Edit_Pos", "Edit_Size", "MsgIncrement" } },
    [LAY_UNITS] = { "UnitItemPalette", { "MenuRowH", "MenuDivW" } },
};

/* A text file of the data as one string, the INI parser's input; NULL, logged, when the data has no such file. Map
 * Properties (ed_props.c) and the script window (ed_script.c) read their own files with it. */
char *Ed_ReadText(cstring_t name) {
    void *buf;
    int const size = ed.ei.FS_ReadFile(name, &buf);
    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (size < 0) fprintf(stderr, "editor: %s is not in the game data\n", name);
    if (text) memcpy(text, buf, (size_t)size), text[size] = '\0';
    if (size >= 0) ed.ei.FS_FreeFile(buf);
    return text;
}

/* One string as World Editor shows it, into out (ED_MAX_STRING bytes): a value naming another key is that key's value,
 * quotes around it go, and so do the & marks of menu mnemonics (&& is an &). A key the files lack shows as itself. */
void Ed_Resolve(stbIniCache_t const *ini, cstring_t key, char *out) {
    cstring_t value = ini ? Stb_IniCacheFind(ini, "WorldEditStrings", key) : NULL, next;
    for (int i = 0; value && i < ED_STRING_DEPTH && !strncmp(value, "WESTRING_", 9); i++) {
        if (!(next = Stb_IniCacheFind(ini, "WorldEditStrings", value))) break;
        value = next;
    }
    if (!value && ini) fprintf(stderr, "editor: World Editor's strings have no %s; the editor shows the key\n", key);
    if (!value) value = key;
    size_t len = strlen(value), n = 0;
    if (len >= 2 && value[0] == '"' && value[len - 1] == '"') value++, len -= 2;
    for (size_t i = 0; i < len && n + 1 < ED_MAX_STRING; i++) {
        if (value[i] == '&' && ++i >= len) break;
        out[n++] = value[i];
    }
    out[n] = '\0';
}

/* One palette row, "WESTRING_KEY,icon", of section name: the key's string is the button's tooltip. A [BrushSizes] row's
 * size is the number its key names (WESTRING_5 is 5). False, logged, when the row is not KEY,icon. */
static bool Ed_Button(stbIniCache_t const *strings, cstring_t name, cstring_t row, cstring_t value, edButton_t *b,
                      bool sized) {
    char key[ED_MAX_STRING];
    if (sscanf(value, " %159[^,] , %255[^\r\n]", key, b->icon) != 2) {
        fprintf(stderr, "editor: UI\\WorldEditData.txt's row %s of [%s] is not KEY,icon: %s\n", row, name, value);
        return false;
    }
    Ed_Resolve(strings, key, b->text);
    if (!sized) return true;
    /* TODO: World Editor's code gives each size row its size; the row's key is the only place the data names it.
     * Compare the brush sizes with World Editor 1.29.2. */
    if (sscanf(key, "WESTRING_%u", &b->value) != 1 || !b->value)
        fprintf(stderr, "editor: UI\\WorldEditData.txt's row %s of [%s] names no size: %s\n", row, name, key);
    else if (b->value > ED_MAX_BRUSH)
        fprintf(stderr, "editor: [%s] row %s: size %u is cut to %d\n", name, row, b->value, ED_MAX_BRUSH),
            b->value = ED_MAX_BRUSH;
    return true;
}

/* Apply Cliff: [CliffBrushes]' rows are its layer brushes in row order, which World Editor's code gives their actions
 * (their keys name them, WESTRING_DECTWO to WESTRING_INCTWO); a row past the five layer brushes is logged and left
 * out. Then the [MiscBrushes] rows, each after Apply Texture's tiles or Apply Cliff's layers; one the file lacks is
 * logged and left out. */
static void Ed_LoadMiscBrushes(stbIniCache_t const *ini, stbIniCache_t const *strings) {
    edPalette_t *cliff = &ed.pal[PAL_CLIFF];
    uint32_t const layers = BRUSH_DEEP_WATER - BRUSH_DEC_TWO;
    if (cliff->count > layers)
        fprintf(stderr, "editor: [CliffBrushes] has %u rows, %u layers\n", cliff->count, layers), cliff->count = layers;
    FOR_LOOP(i, cliff->count) cliff->rows[i].value = BRUSH_DEC_TWO + i;
    FOR_LOOP(i, sizeof(ed_misc) / sizeof(*ed_misc)) {
        cstring_t const value = Stb_IniCacheFind(ini, "MiscBrushes", ed_misc[i].key);
        edPalette_t *pal = ed_misc[i].brush >= BRUSH_DEC_TWO ? cliff : &ed.misc;
        edButton_t *b = &pal->rows[pal->count];
        if (!value) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [MiscBrushes]\n", ed_misc[i].key);
        else if (Ed_Button(strings, "MiscBrushes", ed_misc[i].key, value, b, false))
            b->value = ed_misc[i].brush, pal->count++;
    }
}

/* [TileSets]: each base tileset's letter and its name's key (WESTRING_LOCALE_..., which UI\WorldEditGameStrings.txt
 * holds), "L=WESTRING_LOCALE_LORDAERON_SUMMER,<Blight texture>", in the file's order, which Modify Tileset's menus
 * keep. The INI cache finds a key but keeps no order, so the section's lines are read from the text; a line that is
 * not LETTER=KEY,... (the //#LINENOBETA marks) is passed over. */
static void Ed_LoadTilesets(cstring_t text, stbIniCache_t const *strings) {
    cstring_t at = text ? strstr(text, "[TileSets]") : NULL;
    ed.num_tilesets = 0;
    if (!at) fprintf(stderr, "editor: UI\\WorldEditData.txt has no [TileSets]\n");
    for (at = at ? strchr(at, '\n') : NULL; at && at[1] != '['; at = strchr(at + 1, '\n')) {
        char id, key[ED_MAX_STRING];
        if (sscanf(at + 1, "%c=%159[^,\r\n]", &id, key) != 2 || id == '/') continue;
        if (ed.num_tilesets == ED_MAX_TILESETS) {
            fprintf(stderr, "editor: [TileSets] lists more than %d tilesets; the rest are left out\n", ED_MAX_TILESETS);
            break;
        }
        ed.tilesets[ed.num_tilesets] = (edTilesetRow_t){ .id = (uint8_t)id };
        Ed_Resolve(strings, key, ed.tilesets[ed.num_tilesets++].name);
    }
}

/* What a painted vertex and the Smooth brush follow: [TerrainCellRarity]'s weight for each cell id (00 to 17, summed
 * to draw from), [WorldEditMisc]'s Smooth weights; and the [MiscBrushes] buttons. What the file lacks is logged and
 * stays 0 (Ed_LoadData cleared it): without rarities a painted vertex keeps the cell it has, without weights Smooth
 * changes nothing. */
static void Ed_LoadTerrainData(stbIniCache_t const *ini, stbIniCache_t const *strings) {
    Ed_LoadMiscBrushes(ini, strings);
    FOR_LOOP(i, ED_CELL_IDS) {
        char key[ED_ROW_KEY];
        snprintf(key, sizeof(key), "%02u", i);
        cstring_t const value = Stb_IniCacheFind(ini, "TerrainCellRarity", key);
        ed.rarity[i] = value ? (uint32_t)atoi(value) : 0, ed.rarity_sum += ed.rarity[i];
        if (!value) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [TerrainCellRarity]\n", key);
    }
    FOR_LOOP(i, 2) {
        cstring_t const value = Stb_IniCacheFind(ini, "WorldEditMisc", ed_smooth_keys[i]);
        if (!value || sscanf(value, "%f , %f", &ed.smooth[i][0], &ed.smooth[i][1]) != 2)
            ed.smooth[i][0] = ed.smooth[i][1] = 0,
            fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s w1,w2 in [WorldEditMisc]\n", ed_smooth_keys[i]);
    }
}

/* The Doodad palette's categories: [DoodadCategories]' rows, then [DestructibleCategories]', in file order, each
 * "WESTRING_KEY,icon" under the one letter the tables' category column names. A section without rows, a key that is no
 * letter and rows past ED_MAX_CATEGORIES are logged and left out. */
static void Ed_LoadCategories(stbIniCache_t const *ini, stbIniCache_t const *strings) {
    edd.num_cats = 0;
    FOR_LOOP(t, W3_PLACE_TABLES) {
        stbIniPair_t *rows;
        cstring_t const name = ed_category_sections[t];
        uint32_t const n = Stb_IniCacheKeys(ini, name, &rows);
        if (!n) fprintf(stderr, "editor: UI\\WorldEditData.txt has no rows in [%s]\n", name);
        FOR_LOOP(i, n) {
            edCategory_t *c = &edd.cats[MIN(edd.num_cats, ED_MAX_CATEGORIES - 1)];
            if (edd.num_cats == ED_MAX_CATEGORIES) {
                fprintf(stderr, "editor: [%s] from %s on: past %u categories\n", name, rows[i].key, ED_MAX_CATEGORIES);
                break;
            }
            if (strlen(rows[i].key) != 1) fprintf(stderr, "editor: [%s]'s key %s is no letter\n", name, rows[i].key);
            else if (Ed_Button(strings, name, rows[i].key, rows[i].value, &c->b, false))
                c->b.value = (uint8_t)rows[i].key[0], c->table = (w3PlaceTable_t)t, edd.num_cats++;
        }
        free(rows);
    }
}

/* The terrain palette from UI\WorldEditData.txt: each section's rows from 0 until the first missing one, the palette's
 * button size and the colour over the chosen buttons (WorldEditColors are alpha, red, green, blue). Strings for the
 * buttons come from the strings file, which is still open. What the file lacks is logged and stays 0. */
static void Ed_LoadData(stbIniCache_t const *strings) {
    char *text = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    uint32_t argb[4] = { 0 };
    if (text && !ok) fprintf(stderr, "editor: UI\\WorldEditData.txt does not parse\n");
    memset(ed.pal, 0, sizeof(ed.pal)), memset(&ed.misc, 0, sizeof(ed.misc)), edd.num_cats = 0;
    memset(ed.rarity, 0, sizeof(ed.rarity)), memset(ed.smooth, 0, sizeof(ed.smooth)), ed.rarity_sum = 0;
    FOR_LOOP(p, PAL_COUNT) {
        char row[ED_ROW_KEY];
        cstring_t value;
        while (ok && ed_palette_sections[p] && ed.pal[p].count < ED_PALETTE_ROWS) {
            snprintf(row, sizeof(row), "%u", ed.pal[p].count);
            if (!(value = Stb_IniCacheFind(&ini, ed_palette_sections[p], row))) break;
            Ed_Button(strings, ed_palette_sections[p], row, value, &ed.pal[p].rows[ed.pal[p].count++],
                      p == PAL_SIZE_CIRCLE || p == PAL_SIZE_SQUARE);
        }
        if (ok && ed_palette_sections[p] && !ed.pal[p].count)
            fprintf(stderr, "editor: UI\\WorldEditData.txt has no rows in [%s]\n", ed_palette_sections[p]);
    }
    if (ed.pal[PAL_SHAPE].count > ED_SHAPES)
        fprintf(stderr, "editor: [BrushShapes] has %u rows; sizes exist for %d\n", ed.pal[PAL_SHAPE].count, ED_SHAPES),
            ed.pal[PAL_SHAPE].count = ED_SHAPES;
    cstring_t const size = ok ? Stb_IniCacheFind(&ini, "Palette", "ButtonSize_Medium") : NULL;
    cstring_t const color = ok ? Stb_IniCacheFind(&ini, "WorldEditColors", "SelectedButtonOverlay") : NULL;
    ed.button = size ? atoi(size) : 0;
    if (ok && !size) fprintf(stderr, "editor: UI\\WorldEditData.txt has no ButtonSize_Medium in [Palette]\n");
    if (ok && (!color || sscanf(color, "%u , %u , %u , %u", &argb[0], &argb[1], &argb[2], &argb[3]) != 4))
        fprintf(stderr, "editor: UI\\WorldEditData.txt has no SelectedButtonOverlay A,R,G,B in [WorldEditColors]\n");
    ed.picked = nk_rgba((int)argb[1], (int)argb[2], (int)argb[3], (int)argb[0]);
    if (ok) Ed_LoadTerrainData(&ini, strings), Ed_LoadCategories(&ini, strings), Ed_DoodadDefault(&ini);
    Ed_LoadModels(ok ? &ini : NULL);
    Ed_LoadUnits(strings, ok ? &ini : NULL);
    Ed_PickLoad(ok ? &ini : NULL, strings);
    Ed_LoadTilesets(ok ? text : NULL, strings);
    Stb_IniCacheFree(&ini);
    free(text);
}

/* The rows of a table of the data through its schema; 0, logged, when it has none. Map Properties reads its weather
 * and sound environments with it (ed_props.c). */
uint32_t Ed_LoadSlk(cstring_t name, slkField_t const *schema, void **rows, size_t size) {
    char *text = Ed_ReadText(name);
    uint32_t const count = text ? Stb_SlkLoadBuffer(text, schema, rows, size) : 0;
    if (text && !count) fprintf(stderr, "editor: %s has no rows\n", name);
    free(text);
    return count;
}

/* Every ground tile TerrainArt\Terrain.slk lists, as Apply Texture shows it: its name's string and its texture, and
 * its counterparts in the other tilesets, which Modify Tileset converts a map's tiles with. */
static void Ed_LoadTiles(stbIniCache_t const *strings) {
    edTileRow_t *rows = NULL;
    uint32_t const count = Ed_LoadSlk("TerrainArt\\Terrain.slk", ed_tile_schema, (void **)&rows, sizeof(*rows));
    free(ed.tiles), ed.tiles = count ? calloc(count, sizeof(*ed.tiles)) : NULL, ARRAY_COUNT(ed.tiles) = 0;
    if (count && !ed.tiles) fprintf(stderr, "editor: out of memory for TerrainArt\\Terrain.slk's %u tiles\n", count);
    FOR_LOOP(i, ed.tiles ? count : 0) {
        edButton_t *b = &ed.tiles[ARRAY_COUNT(ed.tiles)++];
        cstring_t const id = (char const *)&rows[i].id;
        b->value = rows[i].id;
        if (rows[i].name) Ed_Resolve(strings, rows[i].name, b->text);
        else snprintf(b->text, sizeof(b->text), "%.4s", id);
        snprintf(b->icon, sizeof(b->icon), "%s\\%s", rows[i].dir ? rows[i].dir : "", rows[i].file ? rows[i].file : "");
        if (!rows[i].dir || !rows[i].file || !rows[i].name)
            fprintf(stderr, "editor: TerrainArt\\Terrain.slk's %.4s lacks its dir, file or name\n", id);
        uint32_t n = 0;
        for (cstring_t c = rows[i].convert; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : "")
            if (n < ED_CONVERTS) b->convert[n++] = FS_SLKKey(c);
            else fprintf(stderr, "editor: TerrainArt\\Terrain.slk's %.4s converts to more than %d tiles\n", id,
                         ED_CONVERTS);
    }
    FS_SLKFreeRows(ed_tile_schema, rows, count, sizeof(*rows));
}

/* Every cliff type TerrainArt\CliffTypes.slk lists, as Cliff Type shows it: its name's string and the texture of the
 * ground tile it lays (groundTile, in Terrain.slk, read first); one whose name or tile is missing is logged.
 * TODO: World Editor 1.29.2's Cliff Type buttons are not compared; the ground tile's upper-left cell stands for the
 * cliff here as it does for a tile in Apply Texture. */
static void Ed_LoadCliffs(stbIniCache_t const *strings) {
    edCliffRow_t *rows = NULL;
    uint32_t const count = Ed_LoadSlk("TerrainArt\\CliffTypes.slk", ed_cliff_schema, (void **)&rows, sizeof(*rows));
    free(ed.cliffs), ed.cliffs = count ? calloc(count, sizeof(*ed.cliffs)) : NULL, ARRAY_COUNT(ed.cliffs) = 0;
    if (count && !ed.cliffs) fprintf(stderr, "editor: out of memory for TerrainArt\\CliffTypes.slk's %u rows\n", count);
    FOR_LOOP(i, ed.cliffs ? count : 0) {
        edButton_t *b = &ed.cliffs[ARRAY_COUNT(ed.cliffs)++];
        cstring_t const id = (char const *)&rows[i].id;
        b->value = rows[i].id, b->ground = rows[i].ground;
        if (rows[i].name) Ed_Resolve(strings, rows[i].name, b->text);
        else snprintf(b->text, sizeof(b->text), "%.4s", id);
        FOR_EACH_ARRAY(edButton_t, t, ed.tiles)
            if (t->value == rows[i].ground) memcpy(b->icon, t->icon, sizeof(b->icon));
        if (!rows[i].name || !b->icon[0])
            fprintf(stderr, "editor: TerrainArt\\CliffTypes.slk's %.4s lacks a name or a Terrain.slk groundTile\n", id);
    }
    FS_SLKFreeRows(ed_cliff_schema, rows, count, sizeof(*rows));
}

/* The strings, then the data whose buttons and objects name strings. UI\WorldEditGameStrings.txt follows
 * UI\WorldEditStrings.txt in one text: its [WorldEditStrings] holds the strings the game shows too, such as the
 * tilesets' and the destructables' names, and a key is looked up in both. */
/* World Editor's strings, kept loaded: the Object Editor shows the table values that name a key (Ed_Strings). */
static stbIniCache_t ed_strings;
static char *ed_strings_text;

stbIniCache_t const *Ed_Strings(void) { return ed_strings.source ? &ed_strings : NULL; }

static void Ed_LoadStrings(void) {
    char *text = Ed_ReadText("UI\\WorldEditStrings.txt"), *game = Ed_ReadText("UI\\WorldEditGameStrings.txt");
    size_t const len = text ? strlen(text) : 0;
    char *both = text && game ? realloc(text, len + strlen(game) + 2) : NULL;
    if (both) text = both, text[len] = '\n', strcpy(text + len + 1, game);
    else if (text && game) fprintf(stderr, "editor: out of memory for UI\\WorldEditGameStrings.txt\n");
    free(game);
    Stb_IniCacheFree(&ed_strings), free(ed_strings_text), ed_strings_text = text;
    bool const ok = text && Stb_IniCacheLoadBuffer(&ed_strings, text);
    stbIniCache_t const *ini = ok ? &ed_strings : NULL;
    if (text && !ok) fprintf(stderr, "editor: World Editor's strings do not parse\n");
    FOR_LOOP(s, S_COUNT) Ed_Resolve(ini, ed_string_keys[s], ed.text[s]);
    Ed_LoadObjects(ini); /* first: it empties the Doodad palette, whose categories Ed_LoadData reads */
    Ed_LoadGameCam(ini);
    Ed_LoadViewEntireMap(ini);
    Ed_LoadGrid(ini);
    Ed_LoadPathView(ini);
    Ed_LoadTools(ini);
    Ed_LoadMiniWin(ini);
    Ed_LoadData(ini);
    Ed_LoadTiles(ini);
    Ed_LoadCliffs(ini);
    Ed_ScriptStrings(ini);
    Ed_LoadProps(ini);
    Ed_LoadScen(ini), Ed_LoadTables(ini);
    Ed_LoadRegions(ini);
    Ed_LoadObjProps(ini);
    Ed_LoadNames(ini);
    Ed_LoadTestMap(ini), Ed_LoadPrefs(ini);
    Ed_LoadCamps();
    Ed_LoadNewMap(ini);
    Ed_LoadMelee(ini);
    Ed_LoadNudge(ini);
    Ed_LoadVariation(ini);
    Ed_LoadBrushSize(ini);
    Ed_LoadGhost();
    Ed_LoadImport(ini), Ed_LoadSound(ini);
    Ed_LoadMisc(ini);
    Ed_LoadStatus(ini);
    Ed_LoadObjEditor(ini); /* last: it names its objects as the palettes do */
}

void Ed_ReadPart(stbIniCache_t const *ini, cstring_t section, cstring_t key, edRect_t *r) {
    char name[ED_MAX_STRING];
    snprintf(name, sizeof(name), "%s_Pos", key);
    cstring_t const pos = Stb_IniCacheFind(ini, section, name);
    snprintf(name, sizeof(name), "%s_Size", key);
    cstring_t const size = Stb_IniCacheFind(ini, section, name);
    *r = (edRect_t){ 0 };
    if (pos) sscanf(pos, "%d , %d", &r->x, &r->y);
    if (size) sscanf(size, "%d , %d", &r->w, &r->h);
    if (!pos && !size)
        fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s_Pos or _Size in [%s]\n", key, section);
}

/* The sections the shell places its dialogs with, through ed_layout_schema; each key it reads and the file lacks is
 * logged and stays 0. */
static void Ed_LoadLayout(void) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    edLayout_t *rows = NULL;
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    uint32_t const count = ok ? Stb_IniDecode(&ini, ed_layout_schema, (void **)&rows, sizeof(*rows)) : 0;
    if (text && !ok) fprintf(stderr, "editor: UI\\WorldEditLayout.txt does not parse\n");
    memset(ed.lay, 0, sizeof(ed.lay));
    FOR_LOOP(s, LAY_COUNT) {
        cstring_t const name = ed_sections[s].name;
        FOR_LOOP(i, count) if (rows[i].name && !strcmp(rows[i].name, name)) ed.lay[s] = rows[i];
        ed.lay[s].name = name;
        for (cstring_t const *key = ed_sections[s].keys; ok && *key; key++)
            if (!Stb_IniCacheFind(&ini, name, *key))
                fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", *key, name);
    }
    FOR_LOOP(p, PART_COUNT)
        if (ok) Ed_ReadPart(&ini, ed_parts[p].section, ed_parts[p].key, &ed.parts[p]);
        else ed.parts[p] = (edRect_t){ 0 };
    FS_SLKFreeRows(ed_layout_schema, rows, count, sizeof(*rows));
    Ed_ScriptLayout(ok ? &ini : NULL);
    Ed_ImportLayout(ok ? &ini : NULL), Ed_SoundLayout(ok ? &ini : NULL);
    Ed_MiscLayout(ok ? &ini : NULL);
    Stb_IniCacheFree(&ini);
    free(text);
}

void Ed_LoadWorldEdit(void) {
    Ed_LoadStrings();
    Ed_LoadLayout();
}

void Ed_FreeWorldEdit(void) {
    Ed_FreeObjEditor(), Ed_FreeObjects(), Ed_FreeUnits(), Ed_FreeModels(), Ed_FreeScen(), Ed_FreeSound(), Ed_FreeMisc();
    Stb_IniCacheFree(&ed_strings), free(ed_strings_text), ed_strings_text = NULL;
    Ed_PickFree();
    free(ed.tiles), free(ed.cliffs);
    ed.tiles = NULL, ARRAY_COUNT(ed.tiles) = 0, ed.cliffs = NULL, ARRAY_COUNT(ed.cliffs) = 0;
}
