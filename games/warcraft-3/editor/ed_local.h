/*
 * ed_local.h - the editor module (libeditor, docs/editor.md): one map document with its undo history, a viewport on
 * the game's renderer with maptool's camera, World Editor's menus, toolbar and dialogs drawn with Nuklear from its own
 * data files, and overlays drawn over the map. client/editor.h loads it; it never reaches the server or game module.
 *
 *   ed_main.c    GetEditorAPI, the frame, window events into Nuklear, the font
 *   ed_we.c      World Editor's data: UI\WorldEditStrings.txt, UI\WorldEditLayout.txt and UI\WorldEditData.txt
 *   ed_doc.c     open, save, save as, the history of edits (move, delete, place, terrain) with undo and redo
 *   ed_view.c    the camera, projecting the map onto the screen, overlays, picking and dragging (ed_view.h)
 *   ed_terrain.c the height, texture and cliff brushes on war3map.w3e, a stroke as one edit, the brush's marks
 *   ed_tileset.c Modify Tileset, Replace Tiles and Replace Cliff Type: the map's tile lists and the vertices on them
 *   ed_path.c    war3map.wpm and war3map.shd follow the edits: the cells an edit touches rebuilt from the game's data
 *   ed_doodad.c  the Doodad palette from Doodads.slk and DestructableData.slk, placing doodads and destructables
 *   ed_props.c   Map Properties and the files' edit; ed_scen.c, ed_scen_tech.c the Scenario dialog (ed_*_data.c)
 *   ed_script.c  the Trigger Editor's window on war3map.j, the check before a save and ScriptErrorDialog
 *   ed_unit.c    the Unit palette from the unit and item tables, placing units, items and start locations;
 *                ed_object.c and ed_object_ui.c the Object Editor (ed_object.h)
 *   ed_region.c  the Region and Camera (ed_camera.c) palettes: drawing, moving, editing, their dialogs (ed_region.h)
 *   ed_ui.c      the menu bar, toolbar, terrain palette, dialogs, the status bar, test-play
 *   ed_control.c scripted control in world units: ed_camera, ed_point, ed_stroke, ed_state (ed_control.h)
 *   ed_gl.c      Nuklear's SDL2 + OpenGL 3 backend, the test build's stand-in in test_editor.c; ed_nuklear.c Nuklear
 */
#ifndef ed_local_h
#define ed_local_h

#include "client/editor.h"
#include "games/warcraft-3/common/w3_mapdoc.h"
#include "games/warcraft-3/common/w3_shadow.h"
#include "ed_nuklear.h"
#include "ed_tileset.h"
#include "ed_script.h"
#include "ed_view.h"
#include "ed_brush.h"

#define ED_MAX_HISTORY 256   // edits; how far undo reaches back before the oldest edit is forgotten
#define ED_MAX_MAPS 4096     // maps the Open dialog lists; common.c's FS_ListMaps stops at the same MAX_FS_MAPS
#define ED_MAX_MARKERS 6000  // doodads and units drawn in one frame, 4 vertices each, inside ED_GL_VERTICES
#define ED_MAX_PATH_RUNS 6000 // pathing runs drawn in one frame, 4 vertices each, inside ED_GL_VERTICES
#define ED_FONT_SIZE 13.0f   // pixels; NotoSans at World Editor's dialog text height: WorldEditLayout.txt's 16-pixel
                             // labels and 18-pixel fields hold it
#define ED_MENU_H 28.0f      // pixels; top menu and workspace preset bar height (matches EDP_BAR_H)
#define ED_TOOLBAR_H 34.0f   // pixels; primary toolbar height (matches EDP_TOOLBAR_H)
#define ED_STATUS_H 24.0f    // pixels; bottom status bar height (matches EDP_STATUS_H)
#define ED_MAX_STRING 160    // bytes; one World Editor string as the shell shows it, mnemonics taken out
#define ED_TOOLBAR_SLOTS 12  // toolbar buttons and gaps: New, Open, Save | Cut, Copy, Paste | Undo, Redo | Test Map
#define ED_TOOL_FADE 96      // alpha of 255; a toolbar icon whose action cannot run, drawn faded where Windows greys it
#define ED_MAX_TILES 16      // ground tiles Apply Texture shows: World Editor 1.29.2 keeps a map to 16, the four ground
                             // bits of war3map.w3e version 11; a version 12 map's further tiles are logged, left out
#define ED_TEXTURE_MISC 3    // [MiscBrushes] rows Apply Texture shows after the map's tiles: Blight, Boundary and
                             // Remove Boundary (ed_we.c's ed_texture_misc)
#define ED_PALETTE_ROWS (ED_MAX_TILES + ED_TEXTURE_MISC) // buttons one palette section holds at most: Apply Texture's
                             // tiles and its [MiscBrushes]; WorldEditData.txt's brush sections have 5 in retail
#define ED_MAX_CLIFFS BZ_WC3_NO_CLIFF_TEXTURE // cliff types a map's vertices can name: their cliff nibble's 0 to 14,
                             // 15 meaning none; Cliff Type and Modify Tileset take this many
#define ED_CELL_IDS 18       // [TerrainCellRarity] ids: 0-15 an extended tile texture's variations, 16 and 17 the
                             // original lower right and upper left cells (r_war3map_utils.c's SetTileUV reads them)
#define ED_CELLS_PER_SIDE 4  // cells along a terrain texture's height: a button shows the upper-left one
#define ED_MAX_BRUSH 16      // vertices; the widest brush: a [BrushSizes] row naming more is cut to this, logged
#define ED_SHAPES 2          // [BrushShapes] rows with sizes: row 0 has [BrushSizes00], row 1 [BrushSizes01]
/* TODO: the tick, steps, fall-off (ed_terrain.c's Ed_Weight) and height range are the editor's own: World Editor
 * 1.29.2 has not been measured for them. Compare a stroke there with one here, vertex for vertex, and replace them. */
#define ED_BRUSH_TICK 100    // milliseconds; a held height brush applies again this often
#define ED_RAISE_STEP 64     // raw height units (4 per world unit); Raise and Lower at the brush's centre per tick: 16
                             // world units, an eighth of a tile
#define ED_NOISE_STEP 48     // raw height units; the most Noise moves a vertex at the centre per tick, either way
#define ED_HEIGHT_MIN 0      // raw height; the lowest a brush takes a vertex: 0x2000 below ground zero
#define ED_HEIGHT_MAX 0x3FFF // raw height; the highest a brush takes a vertex: the 14 bits the water level has too
#define ED_MAX_LAYER 15      // cliff layers; the highest a vertex takes: its 4 layer bits
#define ED_LAYER_SPAN 2      // cliff layers; the most the corners of one cell differ: cliff models exist for 0, 1 and 2
                             // layers up (A, B, C), and no cell of the 187 1.29.2 maps spans more

/* The World Editor strings the shell shows: one key of UI\WorldEditStrings.txt each (ed_we.c's ed_string_keys), a
 * line for each menu, dialog or palette. */
typedef enum {
    S_APPNAME,
    S_MENU_FILE, S_MENU_EDIT, S_MENU_VIEW, S_MENU_OPEN, S_MENU_SAVE, S_MENU_SAVEAS, S_MENU_TESTMAP, S_MENU_EXIT,
    S_MENU_NEW, S_MENU_EDITPREFS, S_MENU_UNDO, S_MENU_REDO, S_MENU_CLEAR, S_MENU_VIEWSELECTION, S_HOTKEY_HOME,
    S_UNDO_TRANSLATE_DOODAD, S_UNDO_TRANSLATE_UNIT, S_UNDO_DELETE_DOODAD, S_UNDO_DELETE_UNIT,
    S_MENU_DOODADS, S_MENU_UNITS, S_MENU_PATHING, S_MENU_REGIONS, S_MENU_RANDOMGROUPS, S_MENU_ITEMTABLES,
    S_TOOLBAR_NEW, S_TOOLBAR_OPEN, S_TOOLBAR_SAVE, S_TOOLBAR_UNDO, S_TOOLBAR_REDO, S_TOOLBAR_TESTMAP,
    S_OK, S_CANCEL, S_YES, S_NO, S_FILTER, S_SAVECHANGES, S_DOODADS, S_UNITS, S_HOTKEY_CTRL, S_HOTKEY_DELETE,
    S_ERROR_CANTOPEN, S_ERROR_CANTLOAD, S_ERROR_CANTSAVE, S_ERROR_CANTEXECUTE, S_ERROR_SYSTEM,
    S_PALETTE_TERRAIN, S_BRUSH_HEIGHT, S_BRUSHSIZE, S_BRUSHSHAPE, S_UNDO_TERRAIN_BRUSH, S_BRUSH_TEXTURE, S_BRUSH_CLIFF,
    S_BRUSH_CLIFFTYPE, S_MENU_ADVANCED, S_MENU_MODTILESET, S_MENU_REPLACETILES, S_MENU_REPLACECLIFFTYPE, S_MENU_RESETTEXVAR,
    S_MODIFYTEXTURES, S_MODTEX_BASETILESET, S_MODTEX_SHIFTLEFT, S_MODTEX_SHIFTRIGHT, S_MODTEX_REMOVETILE,
    S_MODTEX_SPACEUSED, S_MODTEX_SPACELEFT, S_MODTEX_CLIFFNOTE, S_MODTEX_USECUSTOM, S_MODTEX_ADDITIONALTEX,
    S_MODTEX_ADDTILE, S_MODTEX_REPLACETILE, S_WARNING_REVERTINGTILESET, S_RANDOMGROUPS, S_ITEMTABLES,
    S_REPLACE_TILES, S_REPLACE_TILES_OLD, S_REPLACE_TILES_NEW, S_REPLACE_TILES_SWAP,
    S_REPLACE_CLIFFTYPE, S_REPLACE_CLIFFTYPE_OLD, S_REPLACE_CLIFFTYPE_NEW, S_REPLACE_CLIFFTYPE_SWAP,
    S_UNDO_MODIFY_TILESET, S_UNDO_REPLACE_TILES, S_UNDO_REPLACE_CLIFFTYPE,
    S_MENU_LAYER, S_MENU_TERRAIN, S_PALETTE_DOODADS, S_UNDO_ADD_DOODAD, S_PALETTE_UNITS, S_UNDO_ADD_UNIT,
    S_MENU_SCENARIO, S_MAPPROPS, S_MENU_MAPDESCRIPTION, S_MENU_MAPOPTIONS, S_MENU_MAPSIZE, S_MENU_LOADSCREEN,
    S_MENU_PROLOGUE, S_MENU_CAMERAS, S_PALETTE_REGIONS, S_PALETTE_CAMERAS, S_UNDO_ADD_REGION, S_UNDO_DELETE_REGION,
    S_UNDO_MODIFY_REGION, S_UNDO_ADD_CAMERA, S_UNDO_DELETE_CAMERA, S_UNDO_MODIFY_CAMERA, S_MENU_EDITPROPS,
    S_UNDO_MODIFY_DOODAD, S_UNDO_MODIFY_UNIT, S_SCENARIOPROPS, S_MENU_PLAYERPROPS, S_MENU_FORCEPROPS,
    S_MENU_ALLYPRIPROPS, S_MENU_TECHPROPS, S_MENU_ABILITIES, S_MENU_UPGRADEPROPS, S_CUSTOMSCRIPT, S_MENU_MODULE,
    S_MENU_MODULE_SCRIPTS, S_MENU_CLOSEMODULE, S_MENU_VALIDATE, S_UNDO_MODIFY_TRIGGER, S_ERROR_TESTABORTED,
    S_MENU_OBJECTEDITOR, S_WARNING_OVERWRITEFILE, S_MENU_MODULE_SOUND, S_MENU_IMPORTMANAGER, S_MENU_SELECTALL,
    S_MENU_CUT, S_MENU_COPY, S_MENU_PASTE, S_TOOLBAR_CUT, S_TOOLBAR_COPY, S_TOOLBAR_PASTE, S_UNDO_PASTE_DOODAD,
    S_UNDO_PASTE_UNIT, S_PASTEMODE, S_MENU_GAMECONSTANTS, S_MENU_GAMEINTERFACE, S_MISCDATA, S_SKINDATA,
    S_UNDO_TERRAIN_FLIP, S_UNDO_TERRAIN_ROTATE, S_MENU_PASTE_FLIPH, S_MENU_PASTE_FLIPV, S_MENU_PASTE_ROTCW,
    S_MENU_PASTE_ROTCCW, S_UNDO_PASTE_TERRAIN, S_COUNT
} edString_t;

/* The sections of UI\WorldEditLayout.txt the shell places its dialogs with (ed_we.c's ed_sections). */
typedef enum { LAY_BUTTONS, LAY_LABEL, LAY_STRING, LAY_UNITS, LAY_COUNT } edSection_t;

/* One section as ed_we.c's schema reads it, in pixels: positions from the dialog's top left, OKCancelButtons' from its
 * lower right towards the centre. A key the section lacks stays 0, logged when the shell needs it. */
typedef struct {
    cstring_t name;
    int32_t dlg[2], msg_pos[2], msg_size[2], edit_pos[2], edit_size[2], msg_inc; /* StringDialog */
    int32_t okc[2], left[2], right[2];                                          /* OKCancelButtons */
    int32_t height, row, div; /* StandardLabel; UnitItemPalette's MenuRowH, MenuDivW */
} edLayout_t;

/* The terrain palette's sections: UI\WorldEditData.txt's (ed_we.c's ed_palette_sections), a row of buttons each;
 * Apply Cliff, [CliffBrushes] and three [MiscBrushes] rows; and Apply Texture and Cliff Type, which the open map's
 * ground tiles and [MiscBrushes] Blight, and its cliff types, make (ed_ui.c's Ed_PaletteOpen). The Region palette's
 * [RegionBrushes] come last, outside the terrain palette. */
typedef enum { PAL_HEIGHT, PAL_SHAPE, PAL_SIZE_CIRCLE, PAL_SIZE_SQUARE, PAL_TEXTURE, PAL_CLIFF, PAL_CLIFFTYPE,
               PAL_REGION, PAL_COUNT } edPalSection_t;

/* One palette button as a row of WorldEditData.txt gives it, "WESTRING_KEY,icon path", or a ground tile as
 * TerrainArt\Terrain.slk gives it, its name's key and its texture. */
typedef struct {
    char text[ED_MAX_STRING]; /* the key's string, the button's tooltip */
    PATHSTR icon;             /* a WorldEditUI image or a terrain texture, its extension left to the renderer */
    uint32_t gl;              /* the icon's GL texture */
    uint32_t value;           /* [BrushSizes]: the size in vertices, the number in the key (WESTRING_5); a tile or a
                               * cliff type: its id; Apply Cliff and Apply Texture's [MiscBrushes]: its edBrush_t */
    size2_t atlas;            /* a terrain texture's size, whose upper-left cell the button shows; 0 for an icon */
    uint32_t ground;          /* a cliff type: the ground tile it lays (CliffTypes.slk's groundTile) */
    uint32_t convert[ED_CONVERTS]; /* a ground tile: its counterparts in the other tilesets (Terrain.slk's convertTo) */
} edButton_t;

typedef struct {
    edButton_t rows[ED_PALETTE_ROWS];
    uint32_t count;
} edPalette_t;

/* What the viewport can show over the terrain; each is a toggle in the View menu. */
typedef enum { LAYER_DOODADS, LAYER_UNITS, LAYER_PATHING, LAYER_REGIONS, LAYER_CAMERAS, LAYER_COUNT } edLayer_t;

/* The layers' files, as a table: which map file holds the layer and where its list is (doodads, units, regions,
 * cameras); pos is a region's rect, a camera's target. */
typedef struct {
    edString_t name;   /* the View menu's item */
    cstring_t file;    /* the map file */
    size_t size;       /* one record */
    size_t list;       /* offset of the file struct's ARRAY of records */
    size_t pos;        /* offset of the record's pos[3] */
    w3FileKind_t kind;
} edPlace_t;

/* An ARRAY of records seen as bytes: the layout of ARRAY(type, name) for any type. */
typedef struct { ARRAY(uint8_t, recs); } edList_t;

/* The edits, as the Edit menu names them. CMD_MODIFY swaps a record of the list with the one it holds (a properties
 * dialog's OK, or a region's or camera's drag), CMD_OBJECTS is the Object Editor's (rec.objs), CMD_SCRIPT is a run
 * of typing in war3map.j (rec.script), CMD_FILES whole files (ed_filecmd.h), CMD_GROUP several of these as one
 * (ed_group.h). From CMD_TERRAIN on each holds war3map.w3e vertices (rec.terrain): a brush stroke, Modify Tileset
 * (which also holds the tile lists), Replace Tiles, Replace Cliff Type. */
typedef enum {
    CMD_MOVE, CMD_DELETE, CMD_PLACE, CMD_MODIFY, CMD_PROPS, CMD_OBJECTS, CMD_SCRIPT, CMD_FILES, CMD_GROUP, CMD_RESIZE,
    CMD_MISC, CMD_TRIGGERS, CMD_TERRAIN, CMD_TILESET, CMD_REPLACE_TILES, CMD_REPLACE_CLIFFS, CMD_COUNT
} edCmdKind_t;

/* A doodad or unit a terrain edit lifted with the ground under it: its z before and after. */
typedef struct {
    edLayer_t layer;
    uint32_t index;
    float from, to;
} edLift_t;

/* CMD_TERRAIN and the tileset edits: the rectangle of war3map.w3e vertices an edit changed (none: w and h 0), as file
 * bytes before then after, and what stood on them; Modify Tileset's tile lists before and after (NULL for the others).
 * The command owns all of them. */
typedef struct {
    uint32_t x, y, w, h;
    uint8_t *verts;
    ARRAY(edLift_t, lifts);
    edTileset_t *sets;
} edTerrainCmd_t;

/* The war3map.wpm or war3map.shd cells an edit rebuilt (ed_path.c): every rectangle's cells before, then every one's
 * after. A doodad's move rebuilds where it stood and where it stands, a delete where it stood, a terrain stroke around
 * its vertices; the shadows also the cells along the sun from there. The command owns the cells. */
typedef struct {
    w3CellRect_t at[2];
    uint32_t count;
    uint8_t *cells;
} edPathCmd_t;

/* One edit on the document. A delete holds its record while the record is out of the file (done), a placement while
 * it is undone; while the record is in the file the copy here is stale. A modify always holds the other version. */
typedef struct {
    edCmdKind_t kind;
    edLayer_t layer;
    uint32_t index;
    float from[2], to[2], z[2]; /* CMD_MOVE: x and y before and after, and z (ed_height.c) */
    /* CMD_DELETE, CMD_PLACE and CMD_MODIFY; CMD_SCRIPT; from CMD_TERRAIN on; CMD_PROPS: Map Properties' or Scenario's
     * files (ed_props.h); CMD_OBJECTS (ed_object.h); CMD_RESIZE (ed_resize.h); CMD_MISC (ed_misc.h) */
    union { dooDoodad_t doodad; dooUnit_t unit; w3rRegion_t region; w3cCamera_t camera; edTerrainCmd_t terrain;
            struct edProps *props; struct edObjCmd *objs; edScriptCmd_t script; struct edFiles *files;
            struct edCmdGroup *group; struct edResize *resize; struct edMiscCmd *misc;
            struct edTrigCmd *trig; } rec;
    edPathCmd_t path, shade; /* war3map.wpm's cells, war3map.shd's */
    bool melee;              /* the edit changed war3map.w3i's melee flag (ed_melee.c): its Undo and Redo change it back */
    uint32_t req;            /* the AI bridge request that made it (ed_agent.c, Ed_Push), 0 the user's own */
} edCmd_t;

/* The open map. orig is the archive as last read or written: a save with no file changed writes it back as it was. */
typedef struct {
    w3MapDoc_t map;
    ARRAY(uint8_t, orig);
    PATHSTR path;            /* the game path (Maps\...), what +map takes */
    PATHSTR disk;            /* where Save writes; empty for a map inside an archive (Save asks for a name) */
    terrainMask_t blight;    /* each vertex's blight flag, one cell per vertex: the renderer draws blight from it */
    void *place[LAYER_COUNT]; /* dooFile_t, unitsFile_t, w3rFile_t, w3cFile_t: ed_places' layers */
    w3eFile_t *w3e;
    w3iFile_t *w3i;          /* NULL when the map keeps it as read: Modify Tileset then leaves its letter (logged) */
    wpmFile_t *wpm;
    w3Pathing_t pathing;     /* what war3map.wpm is rebuilt from (ed_path.c); repath: it follows the edits */
    bool repath;
    w3Shadows_t shadows;     /* what war3map.shd is baked from (ed_path.c); shd: its cells, NULL when kept as read */
    blobFile_t *shd;
    bool open;
    uint32_t unnamed;        /* archive files no name reaches: a repacked save would lose them */
    edCmd_t history[ED_MAX_HISTORY];
    uint32_t done, count;    /* edits applied, edits kept */
    int32_t saved;           /* done at the last save; -1 once that state has left the history */
} edDoc_t;

typedef struct { edLayer_t layer; int32_t index; } edPick_t;
/* DRAG_OBJECT: ed_region.c's; DRAG_SELECT: ed_select.c's rectangle; DRAG_PAINT: ed_paint.c's stroke */
typedef enum { DRAG_NONE, DRAG_PAN, DRAG_MOVE, DRAG_BRUSH, DRAG_OBJECT, DRAG_SELECT, DRAG_PAINT } edDrag_t;

/* The terrain palette's choice and the stroke under way (ed_terrain.c). */
typedef struct {
    int32_t tool;         /* an edBrush_t; -1: none, the pointer selects and drags */
    uint32_t shape, size; /* rows of [BrushShapes] and of the shape's [BrushSizes] */
    float at[2];          /* where on the map the pointer is, while a stroke is under way */
    uint32_t next;        /* ed.time of the stroke's next tick */
    uint16_t level;       /* Plateau: the height of the vertex the stroke began on */
    uint8_t layer;        /* the cliff and water brushes: the cliff layer of the vertex the stroke began on */
    uint32_t ground;      /* BRUSH_TILE: the war3map.w3e ground tile it paints */
    uint32_t cliff;       /* Cliff Type's choice: the war3map.w3e cliff tile the cliff and water brushes give */
    bool reverse;         /* Smooth: Shift is held, [WorldEditMisc]'s reverse weights apply */
    uint32_t rng;         /* Noise and the tile variations: the generator's state */
    uint8_t *before;      /* the vertices as the stroke found them */
} edBrushState_t;

typedef enum {
    DLG_NONE, DLG_OPEN, DLG_SAVE_AS, DLG_OVERWRITE, DLG_DISCARD, DLG_MAPPROPS, DLG_NEWMAP, DLG_OBJECT, DLG_MISC, DLG_REGION,
    DLG_CAMERA, DLG_COLOR, DLG_RENAME, DLG_TILESET, DLG_REPLACE_TILES, DLG_REPLACE_CLIFFS, DLG_SCENARIO, DLG_OBJPROPS,
    DLG_MODULE, DLG_SCRIPT_ERRORS, DLG_SCRIPT_GUI, DLG_TRIGGER, DLG_TABLES, DLG_MELEE, DLG_PREFS /* DLG_MODULE: the Import Manager's and Sound Editor's */
} edDialog_t;
typedef enum { AFTER_NONE, AFTER_OPEN, AFTER_NEW, AFTER_QUIT } edAfter_t; /* what waits for the discard question */

/* A [TileSets] row of UI\WorldEditData.txt: a base tileset's letter and its name, in the file's order. */
typedef struct { uint8_t id; char name[ED_MAX_STRING]; } edTilesetRow_t;

typedef struct {
    editorImport_t ei;
    refExport_t const *re;
    struct nk_context *nk;
    bool input;               /* nk_input_begin ran for this frame's events */
    edDoc_t doc;
    struct { vec2_t pos; vec3_t angles; float dist, fov; } cam;
    viewDef_t view;           /* the frame's view, for picking until the next one */
    size2_t window;           /* the window in editor pixels: its pixels divided by scale */
    float scale;              /* window pixels per editor pixel: ed_scale, or the desktop's (EdGL_Scale) */
    bool layers[LAYER_COUNT];
    edPick_t sel;
    edDrag_t drag;
    edDialog_t dialog;
    edAfter_t after;
    PATHSTR pending;          /* the map Open chose while the discard question is up */
    char name[MAX_PATHLEN];   /* the Open and Save As fields */
    bool focus;               /* that field takes the keyboard on the dialog's next frame */
    PATHSTR *maps;            /* the Open dialog's list */
    uint32_t num_maps;
    char status[ED_MAX_STRING + MAX_PATHLEN]; /* the last thing that went wrong: World Editor's error and the path */
    char text[S_COUNT][ED_MAX_STRING]; /* World Editor's strings, as shown */
    edLayout_t lay[LAY_COUNT];
    edPalette_t pal[PAL_COUNT];
    int32_t button;           /* [Palette] ButtonSize_Medium: a palette button's side in pixels */
    struct nk_color picked;   /* [WorldEditColors] SelectedButtonOverlay, over the chosen palette buttons */
    ARRAY(edButton_t, tiles); /* TerrainArt\Terrain.slk's ground tiles, Apply Texture's buttons for any map */
    edPalette_t misc;         /* Apply Texture's [MiscBrushes] after the map's tiles, each value its edBrush_t */
    edTilesetRow_t tilesets[ED_MAX_TILESETS]; /* [TileSets]: the base tilesets Modify Tileset offers */
    uint32_t num_tilesets;
    edRect_t parts[PART_COUNT]; /* the tileset dialogs' parts (ed_we.c's ed_parts) */
    ARRAY(edButton_t, cliffs); /* TerrainArt\CliffTypes.slk's cliff types, Cliff Type's buttons for any map */
    uint32_t rarity[ED_CELL_IDS], rarity_sum; /* [TerrainCellRarity]: how often a painted vertex takes each cell */
    float smooth[2][2];       /* [WorldEditMisc] SmoothBrushWeightsNormal, then Reverse: w1, w2 */
    edBrushState_t brush;
    struct nk_vec2 pointer;   /* the pointer, while it is over the map and not over a window part */
    bool over_map;
    uint32_t icons[ED_TOOLBAR_SLOTS]; /* the toolbar's GL textures; 0 for a gap */
    bool crowded;             /* the last frame had more markers or pathing runs than it draws: zoom in (logged) */
    bool quit;
    uint32_t time;
} edState_t;

extern edState_t ed;
extern edPlace_t const ed_places[LAYER_COUNT];

/* ed_main.c: what went wrong, as World Editor's error with the path on the status bar and in detail in the log */
void Ed_Fail(edString_t error, cstring_t path, cstring_t fmt, ...);

/* ed_we.c */
void Ed_LoadWorldEdit(void);
void Ed_FreeWorldEdit(void);
void Ed_Resolve(stbIniCache_t const *ini, cstring_t key, char *out);
static inline cstring_t Ed_Text(edString_t s) { return ed.text[s]; }

/* ed_doc.c */
bool Ed_Open(cstring_t path);
void Ed_Close(void);
bool Ed_Save(void);
bool Ed_SaveAs(cstring_t path);
bool Ed_WriteCopy(cstring_t path);
bool Ed_Dirty(void);
bool Ed_CanUndo(void);
bool Ed_CanRedo(void);
edCmd_t const *Ed_UndoCmd(void);
edCmd_t const *Ed_RedoCmd(void);
void Ed_Undo(void);
void Ed_Redo(void);
void Ed_Move(edLayer_t layer, uint32_t index, float const from[2], float const to[2]);
void Ed_Delete(edLayer_t layer, uint32_t index);
bool Ed_Place(edLayer_t layer, void const *rec);
void Ed_Modify(edLayer_t layer, uint32_t index, void const *rec);
edList_t *Ed_List(edLayer_t layer);
float *Ed_Pos(edLayer_t layer, uint32_t index);
bool Ed_TestPlayArgs(cstring_t map, cstring_t const **args, uint32_t *count);
void Ed_Push(edCmd_t const *cmd);

/* ed_terrain.c */
uint32_t Ed_VertSize(void);
uint8_t *Ed_Verts(void);
uint16_t Ed_Height(uint32_t x, uint32_t y);
war3mapVertex_t Ed_Vertex(uint32_t x, uint32_t y);
bool Ed_BrushTick(edBrush_t tool, float x, float y);
bool Ed_BrushBegin(float x, float y);
void Ed_BrushMove(float x, float y);
void Ed_BrushFrame(void);
void Ed_BrushEnd(void);
void Ed_TerrainOpen(void);
void Ed_TerrainClose(void);
void Ed_TerrainApply(edCmd_t const *cmd, bool forward);
void Ed_TerrainFree(edCmd_t *cmd);
void Ed_TerrainPush(edCmd_t *cmd, uint8_t *before);
void Ed_Redraw(void);
size_t Ed_VertBytes(void);
uint8_t *Ed_Vert(uint8_t *verts, uint32_t x, uint32_t y);
void Ed_SetCliffType(uint32_t x, uint32_t y, uint32_t cliff);
void Ed_SetTile(uint32_t x, uint32_t y, uint32_t tile);
void Ed_DrawBrush(struct nk_command_buffer *out);

/* ed_path.c */
w3PathTables_t *Ed_PathTables(void);
void Ed_LoadPathing(void);
void Ed_FreePathing(void);
void Ed_PathOpen(void);
void Ed_PathPlace(edCmd_t *cmd);
void Ed_PathBegin(edCmd_t *cmd);
void Ed_PathEnd(edCmd_t *cmd);
void Ed_PathApply(edCmd_t const *cmd, bool forward);
void Ed_PathFree(edCmd_t *cmd);
void Ed_PathTiles(void);

/* ed_ui.c */
void Ed_UIInit(void);
nk_flags Ed_BarFlags(void);
float Ed_TitleH(void);
void Ed_PaletteOpen(void);
void Ed_UIFrame(void);
void Ed_Shortcut(SDL_Event const *event);
void Ed_Ask(edAfter_t after);
void Ed_TestPlay(void);
bool Ed_HasMap(void);
void Ed_Grey(bool on);
bool Ed_DialogBegin(cstring_t id, cstring_t title, float w, float h);
void Ed_DialogEnd(bool shown);
void Ed_Put(float x, float y, float w, float h);
int Ed_Buttons(float w, float h, edString_t const *labels, uint32_t count);
bool Ed_PalButton(edButton_t const *b, bool chosen);
bool Ed_MenuRow(cstring_t label, cstring_t keys, bool can);
float Ed_TextWidth(cstring_t text);
cstring_t Ed_Title(edString_t s, char *out, size_t size);

#endif
