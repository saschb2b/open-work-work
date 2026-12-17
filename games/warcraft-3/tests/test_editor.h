/*
 * test_editor.h - the map editor's test hand (test_editor.c, docs/editor.md): the editor runs through the host's real
 * loop CL_EditorRun, Nuklear's device and the renderer are stand-ins that keep what a frame drew, and a test's step
 * pushes clicks, keys and typing between frames. test_editor.c tests the shell, test_editor_terrain.c the terrain
 * palette, its height brushes and Apply Texture, test_editor_cliff.c Apply Cliff and Cliff Type, test_editor_pathing.c
 * the pathing, test_editor_tileset.c the Advanced menu's tileset dialogs and the boundary brushes,
 * test_editor_newmap.c File > New Map, test_editor_doodads.c the Doodad palette and placing, test_editor_units.c the
 * Unit palette and placing, test_editor_shadows.c the baked shadows, test_editor_models.c the placements drawn as their
 * models, test_editor_props.c the Map Properties dialog, test_editor_scen.c the Scenario dialog and the map script,
 * test_editor_regions.c the Region and Camera palettes, test_editor_objprops.c the properties dialogs of placed
 * objects, test_editor_script.c the script window, its check and ScriptErrorDialog, test_editor_control.c scripted
 * control through com_cmdfile, test_editor_objects.c the Object Editor, test_editor_upgrades.c its Upgrades tab,
 * test_editor_import.c the Import Manager, test_editor_sound.c the Sound Editor, test_editor_misc.c the Advanced
 * menu's Gameplay Constants and Game Interface.
 */
#ifndef test_editor_h
#define test_editor_h

#include "client/client.h"
#include "client/cl_editor.h"
#include "games/warcraft-3/editor/ed_local.h"
#include "games/warcraft-3/editor/ed_grid.h"
#include "test.h"

#define TE_WINDOW_W 1280   // pixels; the stand-in's window, as the launcher tests'
#define TE_WINDOW_H 720    // pixels
#define TE_MAX_FRAMES 400  // editor frames before com_frame_limit closes the editor: a stuck step fails
#define TE_MAX_TEXTS 1024  // texts kept from one frame; modern dock workspace + outliner + tabs draw more labels
#define TE_MAX_SQUARES 64  // filled squares kept from one frame: the fixtures' 9 markers and a few checkbox marks
#define TE_MAX_OUTLINES 32 // square outlines kept from one frame: the Doodad palette's placing preview and a few
#define TE_MAX_TRIS 16     // filled triangles kept from one frame: Map Size's 8 arrows and a few drop-downs'
#define TE_MAX_ARGS 12     // StartGame arguments kept; test-play with untouched options passes 11
#define TE_TYPE_CHUNK 15   // bytes TE_TypeLines types a step: Nuklear keeps NK_INPUT_MAX (16) less its terminator
#define TE_MAX_IMAGES 256  // images kept from one frame: the toolbars', a palette's and the Trigger Editor's
#define TE_MAX_TEXTURES 128 // textures the stand-in renderer loads: the same icons and the tiles, about 60
#define TE_SLOP 1.5f       // pixels; how far a marker's centre may sit from its record's projection (Nuklear's shorts)
#define TE_ATLAS_W 512     // pixels; a terrain texture's width in the stand-in renderer: an extended tile texture
#define TE_ATLAS_H 256     // pixels; its height, 64-pixel cells; Blight's side, so its cells are 64 too
#define TE_ICON 32         // pixels; a WorldEditUI icon's side in the stand-in renderer
#define TE_MAX_MODELS 32   // models the stand-in renderer loads: the fixtures' placed types and World Editor's 4 own
#define TE_MAX_ENTITIES 32 // entities kept from one render: the fixture maps place 11 and a preview
#define TE_MARKER 8.0f     // pixels; a marker's side unselected, ed_view.c's ED_MARKER twice: a selected one is larger
#define TE_STAND 7         // the frame the stand-in renderer gives a model's "stand" sequence
#define TE_PATHING "Maps\\Editor\\Pathing.w3m" /* the pathing fixture map (tools/wc3fixturegen.py pathing) */
#define TE_PATHING_TFT "Maps\\Editor\\Pathing.w3x" /* the same in The Frozen Throne's format (pathing-tft) */
#define TE_V(x) (-512.0f + 128.0f * (x))      /* the pathing map's vertex x (or y) in world units */
#define TE_UNSET 0x01 // WC3_PATH_* value of every pathing map cell: bit 0 is no flag, so no rule builds it

typedef struct {
    char text[160];
    struct nk_rect rect;
    struct nk_color color;
} teText_t;

/* A test's script: called after each editor frame, so it sees that frame and its input lands in the next one. */
typedef void (*teStep_t)(void);

/* What the stand-ins saw during one test. */
typedef struct {
    teText_t texts[TE_MAX_TEXTS];
    uint32_t num_texts;
    struct nk_rect squares[TE_MAX_SQUARES];
    struct nk_color square_colors[TE_MAX_SQUARES];
    uint32_t num_squares;
    struct nk_rect outlines[TE_MAX_OUTLINES]; /* square outlines: the placing preview */
    uint32_t num_outlines;
    struct {
        int id;                  /* the texture's GL name */
        struct nk_rect rect;
        uint8_t alpha;
        float lift;               /* the lightness ed_gl.c lifts its pixels by (Ed_IconLift): 0 for game art */
        unsigned short region[4]; /* the part of the texture drawn, in its pixels; 0 0 0 0 for the whole */
    } images[TE_MAX_IMAGES];
    uint32_t num_images;
    PATHSTR textures[TE_MAX_TEXTURES]; /* LoadTexture's names; texture i has the GL name i + 1 */
    uint32_t num_textures;
    uint32_t fills, strokes;  /* filled and outlined polygons of the last frame: pathing runs, regions, a brush */
    uint32_t circles;         /* filled circles of the last frame: none since a brush is outlined */
    struct nk_vec2 tris[TE_MAX_TRIS]; /* filled triangles' centres: symbol buttons' arrows */
    uint32_t num_tris;
    uint32_t frames, stage, renders;
    uint32_t maximized;       /* re.SetWindowState(WINDOW_MAXIMIZED) calls */
    float desktop;            /* EdGL_Scale's answer, the desktop's UI scale; 0 is 1 */
    float density;            /* EdGL_Density's answer, drawable pixels per window pixel; 0 is 1 */
    uint32_t fogless;         /* renders whose view turned the fog of war off (RDF_NOFOG) */
    uint32_t blighted;        /* the last render's view: cells of its terrain mask that are set */
    terrainMask_t mask;       /* the last render's terrain mask, its cells the editor's */
    vec4_t water;             /* the last render's water tint (viewDef_t.waterBaseColor) */
    uint32_t wait;            /* frames the step skips: input changes what the frame after next draws */
    bool release;             /* a click's button goes up after the next frame */
    uint8_t button, clicks;   /* the button the last press pushed down and its clicks, which the release repeats */
    float mx, my;             /* the pointer */
    teStep_t step;
    char map[MAX_PATHLEN];    /* the renderer's map (RegisterMap); empty once let go */
    char args[TE_MAX_ARGS][MAX_PATHLEN];
    uint32_t num_args, starts; /* StartGame */
    uint32_t updates;         /* UpdateMapFile calls but war3map.shd's; the last one's file is kept */
    char update_name[MAX_PATHLEN];
    ARRAY(uint8_t, update);
    uint32_t parts;           /* UpdateMapFilePart calls (each also counts in updates); the last one's rectangle */
    mapFilePart_t part;       /* its data is not kept: update holds the file */
    uint32_t strays;          /* vertices a part's file changed outside its rectangle, since TE_Begin: never any */
    uint32_t shades;          /* UpdateMapFile calls with war3map.shd; the last one's cells are kept */
    ARRAY(uint8_t, shade);
    PATHSTR models[TE_MAX_MODELS]; /* LoadModel's names; model i is i + 1 bytes into a stand-in block */
    uint32_t num_models, loads[TE_MAX_MODELS], refs[TE_MAX_MODELS]; /* LoadModel calls; references held */
    bool loadable[TE_MAX_MODELS]; /* the data holds the file as the renderer looks for it: GetModelInfo answers */
    uint32_t forgets;             /* FS_Changed calls: files whose cached models, textures and sounds were let go */
    renderEntity_t ents[TE_MAX_ENTITIES]; /* the last render's entities, the first TE_MAX_ENTITIES */
    uint32_t num_ents;
    PATHSTR home;
    editorExport_t ex;        /* the module CL_EditorRun drives */
} teState_t;

extern teState_t te;
extern struct nk_context te_nk;
extern editorImport_t const te_import; /* the engine's import as CL_EditorRun fills it, StartGame recorded */
void S_PlaySoundFile(cstring_t path);  /* sound/s_local.h's; test_editor_sound.c's stand-in mixer keeps the path */

teText_t const *TE_Find(cstring_t text);
/* A fixture text of an edition: text with each # the edition's letter (R, X), written to out. */
cstring_t TE_Tagged(cstring_t text, char tag, char *out, size_t size);
bool TE_Drawn(cstring_t part);
bool TE_Grey(cstring_t text);
void TE_Move(float x, float y);
void TE_Press(float x, float y, uint8_t button, uint8_t clicks);
void TE_Down(float x, float y);
void TE_DoubleClick(float x, float y);
void TE_Up(void);
bool TE_Click(cstring_t label);
void TE_Key(SDL_Keycode sym, uint16_t mod);
void TE_Drop(SDL_EventType type, cstring_t file);
void TE_Type(cstring_t text);
bool TE_TypeLines(cstring_t *text); /* test_editor_script.c */
bool TE_ClickModule(cstring_t label); /* test_editor_import.c: a click on a text of a module window, not the menu bar's */
void TE_Close(void);
float TE_Marker(edLayer_t layer, uint32_t index);
renderEntity_t const *TE_Entity(edLayer_t layer, uint32_t index);
bool TE_Shown(edLayer_t layer, uint32_t index);
bool TE_Selected(edLayer_t layer, uint32_t index);
uint32_t TE_ShownCount(edLayer_t layer);
cstring_t TE_ModelName(model_t const *model);
uint8_t *TE_ReadSaved(cstring_t path, uint32_t *size);
void TE_RemoveSaved(cstring_t path);
bool TE_SameAs(cstring_t saved, cstring_t original);
uint8_t TE_Icon(cstring_t suffix, float *x, float *y);
uint8_t TE_IconN(cstring_t suffix, uint32_t nth, float *x, float *y);
uint8_t *TE_Copy(void);
void TE_Restore(uint8_t const *copy);
uint32_t TE_Changed(uint8_t const *copy);
bool TE_RendererHasDoc(void);
bool TE_UpdateMapFilePart(cstring_t name, mapFilePart_t const *part); /* test_editor_stroke.c */
void TE_ForgetUpdate(void);
uint8_t TE_Cell(uint32_t x, uint32_t y);
uint32_t TE_Rebuilt(uint32_t const r[4]);
edCmd_t const *TE_Stroke(float x, float y);
void TE_Begin(teStep_t step);
/* re.SetWindowState's stand-in (test_editor_window.c): counts the maximisations. */
void TE_SetWindowState(windowState_t state);
void TE_Run(cstring_t map);

#endif
