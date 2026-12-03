/*
 * ed_local.h - the editor module (libeditor, docs/editor.md): one map document with its undo history, a viewport on
 * the game's renderer with maptool's camera, World Editor's menus, toolbar and dialogs drawn with Nuklear from its own
 * data files, and overlays drawn over the map. The engine loads it through client/editor.h; it never reaches the server
 * or the game module.
 *
 *   ed_main.c    GetEditorAPI, the frame, window events into Nuklear, the font
 *   ed_we.c      World Editor's data: UI\WorldEditStrings.txt and UI\WorldEditLayout.txt
 *   ed_doc.c     open, save, save as, the history of edits (move, delete) with undo and redo
 *   ed_view.c    the camera, projecting the map onto the screen, overlays, picking and dragging
 *   ed_ui.c      the menu bar, toolbar, dialogs, the status bar, test-play
 *   ed_gl.c      Nuklear's SDL2 + OpenGL 3 backend; the test build replaces it (test_editor.c)
 *   ed_nuklear.c Nuklear itself
 */
#ifndef ed_local_h
#define ed_local_h

#include "client/editor.h"
#include "games/warcraft-3/common/w3_mapdoc.h"
#include "ed_nuklear.h"

#define ED_MAX_HISTORY 256   // edits; how far undo reaches back before the oldest edit is forgotten
#define ED_MAX_MAPS 4096     // maps the Open dialog lists; common.c's FS_ListMaps stops at the same MAX_FS_MAPS
#define ED_MAX_MARKERS 6000  // doodads and units drawn in one frame, 4 vertices each, inside ED_GL_VERTICES
#define ED_MAX_PATH_RUNS 6000 // pathing runs drawn in one frame, 4 vertices each, inside ED_GL_VERTICES
#define ED_FONT_SIZE 13.0f   // pixels; NotoSans at World Editor's dialog text height: WorldEditLayout.txt's 16-pixel
                             // labels and 18-pixel fields hold it
#define ED_MENU_H 24.0f      // pixels; the menu bar's height
#define ED_TOOLBAR_H 30.0f   // pixels; the toolbar's height: World Editor's 16-pixel icons in 22-pixel buttons, and
                             // Nuklear's 4-pixel window padding above and below
#define ED_STATUS_H 22.0f    // pixels; the status bar's height
#define ED_MAX_STRING 160    // bytes; one World Editor string as the shell shows it, mnemonics taken out
#define ED_TOOLBAR_SLOTS 7   // toolbar buttons and gaps: Open, Save | Undo, Redo | Test Map
#define ED_TOOL_FADE 96      // alpha of 255; a toolbar icon whose action cannot run, drawn faded where Windows greys it

/* The World Editor strings the shell shows: one key of UI\WorldEditStrings.txt each (ed_we.c's ed_string_keys). */
typedef enum {
    S_APPNAME,
    S_MENU_FILE,
    S_MENU_EDIT,
    S_MENU_VIEW,
    S_MENU_OPEN,
    S_MENU_SAVE,
    S_MENU_SAVEAS,
    S_MENU_TESTMAP,
    S_MENU_EXIT,
    S_MENU_UNDO,
    S_MENU_REDO,
    S_MENU_CLEAR,
    S_UNDO_TRANSLATE_DOODAD,
    S_UNDO_TRANSLATE_UNIT,
    S_UNDO_DELETE_DOODAD,
    S_UNDO_DELETE_UNIT,
    S_MENU_DOODADS,
    S_MENU_UNITS,
    S_MENU_PATHING,
    S_MENU_REGIONS,
    S_TOOLBAR_OPEN,
    S_TOOLBAR_SAVE,
    S_TOOLBAR_UNDO,
    S_TOOLBAR_REDO,
    S_TOOLBAR_TESTMAP,
    S_OK,
    S_CANCEL,
    S_YES,
    S_NO,
    S_FILTER,
    S_SAVECHANGES,
    S_DOODADS,
    S_UNITS,
    S_HOTKEY_CTRL,
    S_HOTKEY_DELETE,
    S_ERROR_CANTOPEN,
    S_ERROR_CANTLOAD,
    S_ERROR_CANTSAVE,
    S_ERROR_CANTEXECUTE,
    S_ERROR_SYSTEM,
    S_COUNT
} edString_t;

/* The sections of UI\WorldEditLayout.txt the shell places its dialogs with (ed_we.c's ed_sections). */
typedef enum { LAY_BUTTONS, LAY_LABEL, LAY_STRING, LAY_COUNT } edSection_t;

/* One section as ed_we.c's schema reads it, in pixels: positions from the dialog's top left, OKCancelButtons' from its
 * lower right towards the centre. A key the section lacks stays 0, logged when the shell needs it. */
typedef struct {
    cstring_t name;
    int32_t dlg[2], msg_pos[2], msg_size[2], edit_pos[2], edit_size[2], msg_inc; /* StringDialog */
    int32_t okc[2], left[2], right[2];                                          /* OKCancelButtons */
    int32_t height;                                                             /* StandardLabel */
} edLayout_t;

/* What the viewport can show over the terrain; each is a toggle in the View menu. */
typedef enum { LAYER_DOODADS, LAYER_UNITS, LAYER_PATHING, LAYER_REGIONS, LAYER_COUNT } edLayer_t;

/* The two placement layers' files, as a table: which map file holds the layer and where its list is. */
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

typedef enum { CMD_MOVE, CMD_DELETE } edCmdKind_t;

/* One edit on the document. A delete holds its record while the record is out of the file (done); undone, the
 * record is back in the file and the copy here is stale. */
typedef struct {
    edCmdKind_t kind;
    edLayer_t layer;
    uint32_t index;
    float from[2], to[2]; /* CMD_MOVE: x and y before and after */
    union { dooDoodad_t doodad; dooUnit_t unit; } rec; /* CMD_DELETE */
} edCmd_t;

/* The open map. orig is the archive as last read or written: a save with no file changed writes it back as it was. */
typedef struct {
    w3MapDoc_t map;
    ARRAY(uint8_t, orig);
    PATHSTR path;            /* the game path (Maps\...), what +map takes */
    PATHSTR disk;            /* where Save writes; empty for a map inside an archive (Save asks for a name) */
    void *place[LAYER_COUNT]; /* dooFile_t, unitsFile_t for the placement layers */
    w3eFile_t const *w3e;
    wpmFile_t const *wpm;
    w3rFile_t const *w3r;
    bool open;
    uint32_t unnamed;        /* archive files no name reaches: a repacked save would lose them */
    edCmd_t history[ED_MAX_HISTORY];
    uint32_t done, count;    /* edits applied, edits kept */
    int32_t saved;           /* done at the last save; -1 once that state has left the history */
} edDoc_t;

typedef struct { edLayer_t layer; int32_t index; } edPick_t;
typedef enum { DRAG_NONE, DRAG_PAN, DRAG_MOVE } edDrag_t;
typedef enum { DLG_NONE, DLG_OPEN, DLG_SAVE_AS, DLG_DISCARD } edDialog_t;
typedef enum { AFTER_NONE, AFTER_OPEN, AFTER_QUIT } edAfter_t; /* what waits for the discard question */

typedef struct {
    editorImport_t ei;
    refExport_t const *re;
    struct nk_context *nk;
    bool input;               /* nk_input_begin ran for this frame's events */
    edDoc_t doc;
    struct { vec2_t pos; vec3_t angles; float dist, fov; } cam;
    viewDef_t view;           /* the frame's view, for picking until the next one */
    size2_t window;
    bool layers[LAYER_COUNT];
    edPick_t sel;
    edDrag_t drag;
    float drag_from[2];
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
edList_t *Ed_List(edLayer_t layer);
float *Ed_Pos(edLayer_t layer, uint32_t index);
bool Ed_TestPlayArgs(cstring_t map, cstring_t const **args, uint32_t *count);

/* ed_view.c */
void Ed_ResetCamera(void);
void Ed_ViewFrame(uint32_t msec);
void Ed_ViewEvent(SDL_Event const *event);
void Ed_EndDrag(void);
bool Ed_Project(float x, float y, float z, struct nk_vec2 *out);

/* ed_ui.c */
void Ed_UIInit(void);
void Ed_UIFrame(void);
void Ed_Shortcut(SDL_Event const *event);
void Ed_Ask(edAfter_t after);
void Ed_TestPlay(void);

/* ed_gl.c, or the test build's stand-in: Nuklear's device. */
struct nk_context *EdGL_Init(struct nk_font_atlas **atlas);
void EdGL_FontDone(void);
void EdGL_Render(void);
void EdGL_Shutdown(void);

#endif
