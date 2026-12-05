/*
 * test_editor.c - the map editor (games/warcraft-3/editor, docs/editor.md), run through the host's real loop
 * CL_EditorRun with the module linked in. A test's step pushes clicks, keys and typed text into SDL's own queue
 * between frames, as a hand would; Nuklear's device is a stand-in that keeps each frame's texts, marker squares and
 * polygons and images instead of drawing them, and the renderer is a stand-in whose ground is flat at height 0. The
 * maps are the codec fixtures in build/tests/tests.mpq (tools/wc3fixturegen.py); saved maps go to a scratch home folder.
 * World Editor's strings, layout and data come from build/editor-data, one archive per retail archive that
 * holds them (resources-src/EditorData), mounted as the game mounts them: War3x* only in The Frozen Throne. The hand is
 * shared with test_editor_terrain.c through test_editor.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

void test_commands_setup(void);

teState_t te;
struct nk_context te_nk;
static struct nk_font_atlas te_atlas;

/* ------------------------------------------------------------------------------------------------ stand-ins */

/* ed_gl.c's device: no GL, the frame's commands are kept for the hand to read. */
struct nk_context *EdGL_Init(struct nk_font_atlas **atlas) {
    nk_init_default(&te_nk, NULL);
    nk_font_atlas_init_default(&te_atlas);
    nk_font_atlas_begin(&te_atlas);
    *atlas = &te_atlas;
    return &te_nk;
}

void EdGL_FontDone(void) {
    int w, h;
    struct nk_draw_null_texture null;
    nk_font_atlas_bake(&te_atlas, &w, &h, NK_FONT_ATLAS_ALPHA8);
    nk_font_atlas_end(&te_atlas, nk_handle_id(0), &null);
}

void EdGL_Render(void) {
    struct nk_command const *cmd;
    te.num_texts = te.num_squares = te.num_outlines = te.num_images = te.fills = te.strokes = te.circles = 0;
    nk_foreach(cmd, &te_nk) {
        if (cmd->type == NK_COMMAND_IMAGE && te.num_images < TE_MAX_IMAGES) {
            struct nk_command_image const *im = (struct nk_command_image const *)cmd;
            te.images[te.num_images].id = im->img.handle.id, te.images[te.num_images].alpha = im->col.a;
            memcpy(te.images[te.num_images].region, im->img.region, sizeof(im->img.region));
            te.images[te.num_images++].rect = nk_rect(im->x, im->y, im->w, im->h);
        }
        if (cmd->type == NK_COMMAND_TEXT && te.num_texts < TE_MAX_TEXTS) {
            struct nk_command_text const *t = (struct nk_command_text const *)cmd;
            teText_t *out = &te.texts[te.num_texts++];
            snprintf(out->text, sizeof(out->text), "%.*s", t->length, t->string);
            out->rect = nk_rect(t->x, t->y, t->w, t->h), out->color = t->foreground;
        } else if (cmd->type == NK_COMMAND_RECT_FILLED && te.num_squares < TE_MAX_SQUARES) {
            struct nk_command_rect_filled const *r = (struct nk_command_rect_filled const *)cmd;
            if (r->w != r->h) continue;
            te.square_colors[te.num_squares] = r->color;
            te.squares[te.num_squares++] = nk_rect(r->x, r->y, r->w, r->h);
        } else if (cmd->type == NK_COMMAND_RECT && te.num_outlines < TE_MAX_OUTLINES) {
            struct nk_command_rect const *r = (struct nk_command_rect const *)cmd;
            if (r->w == r->h) te.outlines[te.num_outlines++] = nk_rect(r->x, r->y, r->w, r->h);
        } else if (cmd->type == NK_COMMAND_POLYGON_FILLED) te.fills++;
        else if (cmd->type == NK_COMMAND_CIRCLE_FILLED) te.circles++;
        else if (cmd->type == NK_COMMAND_POLYGON) te.strokes++;
    }
    nk_clear(&te_nk);
}

void EdGL_Shutdown(void) {
    nk_font_atlas_clear(&te_atlas);
    nk_free(&te_nk);
}

static size2_t TE_GetWindowSize(void) { return (size2_t){ TE_WINDOW_W, TE_WINDOW_H }; }
static void TE_BeginFrame(void) {}
/* A frame of the map: counted, with the blight its view hands the renderer and its entities. */
static void TE_RenderFrame(viewDef_t const *view) {
    terrainMask_t const *m = &view->terrain_mask;
    te.renders++, te.fogless += !!(view->rdflags & RDF_NOFOG), te.blighted = 0;
    FOR_LOOP(i, m->cells ? m->width * m->height : 0) te.blighted += m->cells[i] != 0;
    te.mask = *m;
    te.num_ents = MIN(view->num_entities, TE_MAX_ENTITIES);
    if (te.num_ents) memcpy(te.ents, view->entities, te.num_ents * sizeof(*te.ents));
}
static void TE_RegisterMap(cstring_t map) { snprintf(te.map, sizeof(te.map), "%s", map ? map : ""); }
static float TE_GetHeightAtPoint(float x, float y) { return (void)x, (void)y, 0.0f; }

/* A map file the editor changed: counted, and the last one kept for the test to read; the shadows apart. */
static bool TE_UpdateMapFile(cstring_t name, void const *data, uint32_t size) {
    bool const shd = !strcmp(name, "war3map.shd");
    uint8_t *copy = malloc(size);
    if (!copy) return false;
    memcpy(copy, data, size), free(shd ? te.shade : te.update);
    if (shd) te.shade = copy, ARRAY_COUNT(te.shade) = size, te.shades++;
    else te.update = copy, ARRAY_COUNT(te.update) = size, te.updates++;
    if (!shd) snprintf(te.update_name, sizeof(te.update_name), "%s", name);
    return true;
}

/* Models are names only, as textures: model i is i + 1 bytes into a stand-in block. One loads (GetModelInfo answers)
 * when the data holds its file, or, as the renderer retries (R_LoadModel), the file without its extension and one
 * trailing digit and with .mdx; otherwise it is the renderer's empty model. */
static char te_model_block[TE_MAX_MODELS + 1];

static bool TE_HasFile(cstring_t name) {
    void *buf;
    int const n = FS_ReadFileQ3(name, &buf);
    if (n >= 0) FS_FreeFile(buf);
    return n >= 0;
}

static model_t *TE_LoadModel(cstring_t name) {
    uint32_t i = 0;
    while (i < te.num_models && strcmp(te.models[i], name)) i++;
    T_ASSERT(i < TE_MAX_MODELS);
    if (i == TE_MAX_MODELS) i--;
    if (i == te.num_models) {
        PATHSTR stem;
        snprintf(stem, sizeof(stem), "%s", name);
        char *end = strrchr(stem, '.') ? strrchr(stem, '.') : stem + strlen(stem);
        if (end > stem && end[-1] >= '0' && end[-1] <= '9') end--;
        snprintf(end, sizeof(stem) - (size_t)(end - stem), ".mdx");
        snprintf(te.models[te.num_models++], sizeof(PATHSTR), "%s", name);
        te.loadable[i] = TE_HasFile(name) || TE_HasFile(stem);
    }
    te.loads[i]++, te.refs[i]++;
    return (model_t *)(te_model_block + i + 1);
}

static uint32_t TE_ModelIndex(model_t const *model) { return (uint32_t)((char const *)model - te_model_block) - 1; }
static void TE_ReleaseModel(model_t *model) { te.refs[TE_ModelIndex(model)]--; }
static bool TE_GetModelInfo(model_t *model, modelInfo_t *info) {
    memset(info, 0, sizeof(*info));
    return te.loadable[TE_ModelIndex(model)];
}
static bool TE_SetEntityAnimFrame(model_t const *model, cstring_t anim, renderEntity_t *entity) {
    entity->frame = entity->oldframe = !strcmp(anim, "stand") && te.loadable[TE_ModelIndex(model)] ? TE_STAND : 0;
    return true;
}

/* The numbered entity nearest the pointer whose origin is within ED_PICK_RADIUS of it on the screen: the stand-in
 * renderer's models are points. */
static bool TE_TraceEntity(viewDef_t const *view, float x, float y, uint32_t *number) {
    float best = 10.0f * 10.0f;
    *number = 0;
    FOR_LOOP(i, view->num_entities) {
        renderEntity_t const *e = &view->entities[i];
        vec3_t const ndc = Matrix4_multiply_vector3(&view->viewProjectionMatrix, &e->origin);
        float const px = (ndc.x + 1) * 0.5f * TE_WINDOW_W, py = (1 - ndc.y) * 0.5f * TE_WINDOW_H;
        float const d = (px - x) * (px - x) + (py - y) * (py - y);
        if (e->number && d <= best) best = d, *number = e->number;
    }
    return *number != 0;
}
static void TE_Screenshot(void) {}
static void TE_WindowChanged(void) {}

/* Textures are names only: texture i is the address i + 1 bytes into a stand-in block, its GL name i + 1. */
static char te_texture_block[TE_MAX_TEXTURES + 1];

static texture_t *TE_LoadTexture(cstring_t name) {
    uint32_t i = 0;
    while (i < te.num_textures && strcmp(te.textures[i], name)) i++;
    if (i == te.num_textures && i < TE_MAX_TEXTURES) snprintf(te.textures[te.num_textures++], sizeof(PATHSTR), "%s", name);
    return (texture_t *)(te_texture_block + i + 1);
}

static uint32_t TE_GetTextureGLName(texture_t const *texture) {
    return (uint32_t)((char const *)texture - te_texture_block);
}

/* A terrain texture is TE_ATLAS_W by TE_ATLAS_H, Blight's TE_ATLAS_H square, a toolbar or palette icon TE_ICON. */
static size2_t TE_GetTextureSize(texture_t const *texture) {
    cstring_t const name = te.textures[TE_GetTextureGLName(texture) - 1];
    return !strncmp(name, "TerrainArt\\Blight", 17) ? (size2_t){ TE_ATLAS_H, TE_ATLAS_H }
         : !strncmp(name, "TerrainArt", 10)           ? (size2_t){ TE_ATLAS_W, TE_ATLAS_H }
                                                     : (size2_t){ TE_ICON, TE_ICON };
}

/* The flat ground under a window pixel: the view ray through it meets z = 0. */
static bool TE_TraceLocation(viewDef_t const *view, float x, float y, vec3_t *point) {
    mat4_t inv;
    float const nx = x / TE_WINDOW_W * 2 - 1, ny = 1 - y / TE_WINDOW_H * 2;
    Matrix4_inverse(&view->viewProjectionMatrix, &inv);
    vec3_t const a = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, 0 });
    vec3_t const b = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, 1 });
    if (fabsf(b.z - a.z) < 1e-6f) return false;
    float const t = -a.z / (b.z - a.z);
    *point = (vec3_t){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, 0 };
    return true;
}

static void TE_Release(void) {
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONUP, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_RELEASED, .x = (int)te.mx, .y = (int)te.my } });
}

/* After each frame: the button of the last click goes up, then the step runs unless it waits. */
static void TE_EndFrame(void) {
    te.frames++;
    if (te.release) TE_Release();
    te.release = false;
    if (te.wait) te.wait--;
    else if (te.step) te.step();
}

static bool TE_StartGame(cstring_t const *args, uint32_t count) {
    te.starts++, te.num_args = MIN(count, TE_MAX_ARGS);
    FOR_LOOP(i, te.num_args) snprintf(te.args[i], sizeof(te.args[i]), "%s", args[i]);
    return true;
}

static void TE_ListMaps(void (*callback)(cstring_t path, void *user), void *user) { FS_ListMaps(callback, user); }

/* The engine's import as CL_EditorRun fills it, for tests that drive the document directly; StartGame records. */
editorImport_t const te_import = {
    .version = EDITOR_API_VERSION,
    .re = &re,
    .FS_ReadFile = FS_ReadFileQ3,
    .FS_FreeFile = FS_FreeFile,
    .FS_ListMaps = TE_ListMaps,
    .FS_LoosePath = FS_ResolveLoosePath,
    .FS_UserMapPath = FS_UserMapDiskPath,
    .CvarString = Cvar_String,
    .StartGame = TE_StartGame,
};

/* CL_EditorRun's module entry point: the real one, with test-play's process start recorded instead. */
static editorExport_t TE_GetEditorAPI(editorImport_t const *import) {
    editorImport_t copy = *import;
    copy.StartGame = TE_StartGame;
    return te.ex = GetEditorAPI(&copy);
}

/* ------------------------------------------------------------------------------------------------ the hand */

teText_t const *TE_Find(cstring_t text) {
    for (uint32_t i = te.num_texts; i-- > 0;)
        if (!strcmp(te.texts[i].text, text)) return &te.texts[i];
    return NULL;
}

bool TE_Drawn(cstring_t part) {
    FOR_LOOP(i, te.num_texts) if (strstr(te.texts[i].text, part)) return true;
    return false;
}

/* Whether a text is drawn in Windows' grey for what cannot be used, rather than black. */
bool TE_Grey(cstring_t text) {
    teText_t const *t = TE_Find(text);
    return t && t->color.r == 109 && t->color.g == 109 && t->color.b == 109;
}

void TE_Move(float x, float y) {
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = (int)x, .y = (int)y,
                                            .xrel = (int)x - (int)te.mx, .yrel = (int)y - (int)te.my } });
    te.mx = x, te.my = y, te.wait = 1;
}

void TE_Down(float x, float y) {
    TE_Move(x, y);
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_PRESSED, .clicks = 1, .x = (int)x, .y = (int)y } });
}

void TE_Up(void) { TE_Release(), te.wait = 1; }

/* A left click (the button goes up after the next frame) on the middle of the text drawn as label. */
bool TE_Click(cstring_t label) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2);
    te.release = true;
    return true;
}

void TE_Key(SDL_Keycode sym, uint16_t mod) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .keysym = { .sym = sym, .mod = mod } } });
    te.wait = 1;
}

/* Typed text, handed to the editor's event handler as SDL_PollEvent hands it one; Nuklear takes at most
 * NK_INPUT_MAX - 1 bytes a frame, so longer text is typed over several steps. Not through SDL's queue: sdl2-compat
 * (MSYS2's SDL2) crashed on an SDL_TEXTINPUT that SDL_PushEvent queued, as on test_launcher.c's dropped folders;
 * text the system types is not affected. */
static void TE_Type(cstring_t text) {
    SDL_Event e = { .text = { .type = SDL_TEXTINPUT } };
    snprintf(e.text.text, sizeof(e.text.text), "%s", text);
    te.ex.Event(&e);
    te.wait = 1;
}

/* Map paths drawn in the frame: the Open dialog's list. */
static uint32_t TE_Listed(void) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strncmp(te.texts[i].text, "Maps\\", 5);
    return n;
}

void TE_Close(void) { SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT }), te.wait = 1; }

/* The drawn square of record index of a placement layer (its side in pixels), centred on the record's projection;
 * 0 when none is drawn there. */
float TE_Marker(edLayer_t layer, uint32_t index) {
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 p;
    if (!Ed_Project(pos[0], pos[1], 0, &p)) return 0;
    FOR_LOOP(i, te.num_squares) {
        struct nk_rect const *r = &te.squares[i];
        if (fabsf(r->x + r->w / 2 - p.x) <= TE_SLOP && fabsf(r->y + r->h / 2 - p.y) <= TE_SLOP) return r->w;
    }
    return 0;
}

/* The last render's entity at record index's position (the first, a preview's after it); NULL when none is. */
renderEntity_t const *TE_Entity(edLayer_t layer, uint32_t index) {
    float const *pos = Ed_Pos(layer, index);
    FOR_LOOP(i, te.num_ents) if (te.ents[i].origin.x == pos[0] && te.ents[i].origin.y == pos[1]) return &te.ents[i];
    return NULL;
}

/* Whether the last frame showed record index: as its model, or as its marker. */
bool TE_Shown(edLayer_t layer, uint32_t index) { return TE_Entity(layer, index) || TE_Marker(layer, index) > 0; }

/* Whether the last frame showed record index selected: its model with the selection circle, or its marker larger. */
bool TE_Selected(edLayer_t layer, uint32_t index) {
    renderEntity_t const *e = TE_Entity(layer, index);
    return e ? (e->flags & RF_SELECTED) != 0 : TE_Marker(layer, index) > TE_MARKER;
}

uint32_t TE_ShownCount(edLayer_t layer) {
    uint32_t n = 0;
    FOR_LOOP(i, ARRAY_COUNT(Ed_List(layer)->recs)) n += TE_Shown(layer, i);
    return n;
}

cstring_t TE_ModelName(model_t const *model) { return model ? te.models[TE_ModelIndex(model)] : ""; }

/* A disk file's bytes, NULL when it cannot be read. */
static uint8_t *TE_ReadDisk(cstring_t path, uint32_t *size) {
    FILE *f = fopen(path, "rb");
    long const len = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    uint8_t *data = len > 0 ? malloc((size_t)len) : NULL;
    bool const ok = data && !fseek(f, 0, SEEK_SET) && fread(data, 1, (size_t)len, f) == (size_t)len;
    if (f) fclose(f);
    if (!ok) return free(data), NULL;
    *size = (uint32_t)len;
    return data;
}

/* A map saved at a user map path, read from its disk file; NULL when there is none. */
uint8_t *TE_ReadSaved(cstring_t path, uint32_t *size) {
    PATHSTR disk;
    return FS_UserMapDiskPath(path, disk, sizeof(disk)) ? TE_ReadDisk(disk, size) : NULL;
}

void TE_RemoveSaved(cstring_t path) {
    PATHSTR disk;
    if (FS_UserMapDiskPath(path, disk, sizeof(disk))) remove(disk);
}

/* The map saved at a user map path has exactly the bytes of a map the data holds. */
bool TE_SameAs(cstring_t saved, cstring_t original) {
    void *orig;
    uint32_t size = 0;
    uint8_t *got = TE_ReadSaved(saved, &size);
    int const len = FS_ReadFileQ3(original, &orig);
    bool const same = got && len > 0 && (uint32_t)len == size && !memcmp(got, orig, size);
    free(got);
    if (len > 0) FS_FreeFile(orig);
    return same;
}

/* A fresh editor test: the stand-ins, World Editor's data in Reign of Chaos, a scratch home folder for saves, the frame
 * limit as a safety net. */
void TE_Begin(teStep_t step) {
    static bool started;
    static cstring_t const editor_data[] = { "War3", "War3Local", "War3x", "War3xLocal" }; /* FS_AddDataDirectory's order */
    char limit[16];
    test_commands_setup();
    if (!started) {
        T_ASSERT(!SDL_InitSubSystem(SDL_INIT_EVENTS));
        FOR_LOOP(i, sizeof(editor_data) / sizeof(*editor_data)) {
            PATHSTR mpq;
            snprintf(mpq, sizeof(mpq), "build/editor-data/%s.mpq", editor_data[i]);
            T_NOT_NULL(FS_AddArchive(mpq));
        }
        started = true;
    }
    re = (refExport_t){ .GetWindowSize = TE_GetWindowSize, .BeginFrame = TE_BeginFrame, .EndFrame = TE_EndFrame,
                        .RenderFrame = TE_RenderFrame, .RegisterMap = TE_RegisterMap,
                        .GetHeightAtPoint = TE_GetHeightAtPoint, .TraceLocation = TE_TraceLocation,
                        .Screenshot = TE_Screenshot, .WindowChanged = TE_WindowChanged,
                        .LoadTexture = TE_LoadTexture, .GetTextureGLName = TE_GetTextureGLName,
                        .GetTextureSize = TE_GetTextureSize, .LoadModel = TE_LoadModel,
                        .ReleaseModel = TE_ReleaseModel, .GetModelInfo = TE_GetModelInfo,
                        .SetEntityAnimFrame = TE_SetEntityAnimFrame, .TraceEntity = TE_TraceEntity,
                        .UpdateMapFile = TE_UpdateMapFile };
    te.num_texts = te.num_squares = te.num_images = te.num_textures = 0;
    te.frames = te.stage = te.renders = te.fogless = te.wait = te.starts = te.num_args = te.updates = 0;
    free(te.update), te.update = NULL, ARRAY_COUNT(te.update) = 0, te.update_name[0] = '\0';
    free(te.shade), te.shade = NULL, ARRAY_COUNT(te.shade) = 0, te.shades = te.num_models = te.num_ents = 0;
    memset(te.loads, 0, sizeof(te.loads)), memset(te.refs, 0, sizeof(te.refs));
    te.release = false, te.step = step, te.map[0] = '\0', te.mx = te.my = 0;
    snprintf(te.home, sizeof(te.home), "%s", Test_TempPath("editor-home"));
    FS_SetHomeDirectory(te.home);
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    snprintf(limit, sizeof(limit), "%d", TE_MAX_FRAMES);
    Cvar_Set("com_frame_limit", limit);
    Cvar_Set("fs_expansion", "0");
    Cvar_Set("fs_expansion_archive_prefix", "War3x"); /* as games/warcraft-3/share/config.cfg sets it */
    Cvar_Set("data", te.home); /* test-play passes the data folder on */
}

/* The editor through the host's loop until it closes itself; the frame limit closing it fails the test. */
void TE_Run(cstring_t map) {
    T_EQ(CL_EditorRun(TE_GetEditorAPI, map), 0);
    T_ASSERT(te.frames < TE_MAX_FRAMES);
    Cvar_Set("com_frame_limit", "0");
    Cvar_Set("data", "");
    te.step = NULL;
}

/* ------------------------------------------------------------------------------------------------ tests */

/* Reign of Chaos by -editor's map: the map shows, Ctrl+S on a map inside an archive asks for a name (suggesting its
 * own below Maps), Ctrl+A and typing replace it, Enter saves; Ctrl+Q quits. The pointer rests on the menu bar at
 * (0, 0) all along: the dialog keeps the keyboard (the bar once took it and the typing went nowhere). */
static void TE_StepSaveAsKeys(void) {
    switch (te.stage) {
    case 0:
        if (!TE_Drawn("Maps\\Codec\\RoC.w3m   Doodads-R: 3   Einheiten-R: 6")) break;
        T_EQ(TE_ShownCount(LAYER_DOODADS), 3u);
        T_EQ(TE_ShownCount(LAYER_UNITS), 6u);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 1:
        if (!TE_Find("Karte speichern unter-R")) break; /* the File item's string without its dots */
        T_ASSERT(TE_Find("Maps\\RoC.w3m") != NULL);
        T_ASSERT(TE_Grey("Datei-R") && TE_Grey("Ansicht-R")); /* the menus wait for the dialog */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 2: TE_Type("Maps\\Saved\\"), te.stage++; break;
    case 3: TE_Type("RoC.w3m"), te.stage++; break;
    case 4: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 5:
        if (TE_Find("Karte speichern unter-R") || strcmp(ed.doc.path, "Maps\\Saved\\RoC.w3m")) break;
        T_ASSERT(TE_Drawn("Maps\\Saved\\RoC.w3m   Doodads-R: 3"));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

/* The Frozen Throne by mouse: File > Open, a filter typed into its field, the map picked in the list and OK; File >
 * Save As and its OK button; closing the window quits with nothing to ask. The window has no map: the status bar's
 * right side is empty. */
static void TE_StepOpenMouse(void) {
    switch (te.stage) {
    case 0: if (!ed.doc.open && TE_Click("Datei-R")) te.stage++; break;
    case 1: if (TE_Click("Karte öffnen-R ...")) te.stage++; break;
    case 2: if (TE_Find("Karte öffnen-R") && TE_Find("Filter-R")) TE_Type("tft.w3x"), te.stage++; break;
    case 3:
        T_EQ(TE_Listed(), 1u); /* the field took the typing (focused after the menu's click): one map matches */
        if (TE_Click("Maps\\Codec\\TFT.w3x")) te.stage++;
        break;
    case 4: if (!strcmp(ed.name, "Maps\\Codec\\TFT.w3x") && TE_Click("OK-R")) te.stage++; break;
    case 5: if (TE_Drawn("Maps\\Codec\\TFT.w3x   Doodads-R: 3   Einheiten-R: 6") && TE_Click("Datei-R")) te.stage++; break;
    case 6: if (TE_Click("Karte speichern unter-R ...")) te.stage++; break;
    case 7: if (TE_Find("Maps\\TFT.w3x") && TE_Click("OK-R")) te.stage++; break;
    case 8: if (!strcmp(ed.doc.path, "Maps\\TFT.w3x") && ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, saves_an_unchanged_map_byte_for_byte) {
    TE_Begin(TE_StepSaveAsKeys);
    TE_RemoveSaved("Maps\\Saved\\RoC.w3m");
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 6u);
    T_ASSERT(te.renders > 0);
    T_EQ(te.fogless, te.renders); /* no server fills a fog of war: the editor shows the whole map */
    T_STREQ(te.map, ""); /* the renderer let go of the map when the editor closed */
    T_ASSERT(TE_SameAs("Maps\\Saved\\RoC.w3m", "Maps\\Codec\\RoC.w3m"));

    TE_Begin(TE_StepOpenMouse);
    TE_RemoveSaved("Maps\\TFT.w3x");
    TE_Run(NULL);
    T_EQ(te.stage, 9u);
    T_ASSERT(TE_SameAs("Maps\\TFT.w3x", "Maps\\Codec\\TFT.w3x"));
}

/* Move, delete, undo, redo on the document; a new edit after an undo ends the redo branch. */
TEST(editor, undo_and_redo_walk_the_document_history) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\TFT.w3x"));
    T_ASSERT(ed.doc.open);
    T_STREQ(te.map, "Maps\\Codec\\TFT.w3x");
    edList_t const *units = Ed_List(LAYER_UNITS);
    T_EQ(ARRAY_COUNT(units->recs), 6u);
    T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), 3u);
    T_ASSERT(!Ed_Dirty() && !Ed_CanUndo() && !Ed_CanRedo());

    float const from[2] = { Ed_Pos(LAYER_DOODADS, 1)[0], Ed_Pos(LAYER_DOODADS, 1)[1] };
    float const to[2] = { from[0] + 64, from[1] - 32 };
    dooUnit_t second, third; /* byte copies: memcmp sees the padding too */
    memcpy(&second, units->recs + 2 * sizeof(dooUnit_t), sizeof(second));
    memcpy(&third, units->recs + 3 * sizeof(dooUnit_t), sizeof(third));
    Ed_Move(LAYER_DOODADS, 1, from, to);
    T_ASSERT(Ed_Dirty() && Ed_CanUndo() && !Ed_CanRedo());
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 1)[0] == to[0] && Ed_Pos(LAYER_DOODADS, 1)[1] == to[1]);
    Ed_Delete(LAYER_UNITS, 2);
    T_EQ(ARRAY_COUNT(units->recs), 5u);
    T_ASSERT(!memcmp(&((dooUnit_t const *)units->recs)[2], &third, sizeof(third)));
    T_EQ(ed.sel.index, -1);

    Ed_Undo();
    T_EQ(ARRAY_COUNT(units->recs), 6u);
    T_ASSERT(!memcmp(&((dooUnit_t const *)units->recs)[2], &second, sizeof(second)));
    T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == 2);
    Ed_Undo();
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 1)[0] == from[0] && Ed_Pos(LAYER_DOODADS, 1)[1] == from[1]);
    T_ASSERT(!Ed_Dirty() && !Ed_CanUndo() && Ed_CanRedo());
    Ed_Undo(); /* nothing left to undo */
    T_EQ(ed.doc.done, 0u);

    Ed_Redo(), Ed_Redo();
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 1)[0] == to[0]);
    T_EQ(ARRAY_COUNT(units->recs), 5u);
    T_ASSERT(!Ed_CanRedo());
    Ed_Undo();
    float const unit_from[2] = { Ed_Pos(LAYER_UNITS, 0)[0], Ed_Pos(LAYER_UNITS, 0)[1] };
    float const unit_to[2] = { unit_from[0] - 100, unit_from[1] };
    Ed_Move(LAYER_UNITS, 0, unit_from, unit_to);
    T_EQ(ed.doc.count, 2u);
    T_ASSERT(!Ed_CanRedo());
    T_EQ(ARRAY_COUNT(units->recs), 6u); /* the undone delete left with its branch */

    T_ASSERT(!Ed_Open("Maps\\Codec\\Missing.w3x")); /* a map that does not open leaves the document as it was */
    T_ASSERT(ed.doc.open && ed.doc.count == 2);
    T_STREQ(ed.doc.path, "Maps\\Codec\\TFT.w3x");
    T_STREQ(ed.status, "Datei kann nicht geöffnet werden-R (Maps\\Codec\\Missing.w3x)"); /* World Editor's error */
    T_ASSERT(!Ed_SaveAs("Scripts\\TFT.w3x")); /* only a map path below Maps */
    T_STREQ(ed.status, "Datei kann nicht gespeichert werden-R (Scripts\\TFT.w3x)");
    ex.Shutdown();
    T_STREQ(te.map, "");
}

/* The history keeps ED_MAX_HISTORY edits: the oldest (a delete, whose record it frees) is forgotten, and with it the
 * saved state, so the map stays changed even when every kept edit is undone. A save, an undo and a new edit lose the
 * saved state too. */
TEST(editor, history_forgets_its_oldest_edit_when_full) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\RoC.w3m"));
    Ed_Delete(LAYER_DOODADS, 0);
    FOR_LOOP(i, ED_MAX_HISTORY) {
        float const from[2] = { (float)i, 0 }, to[2] = { (float)i + 1, 0 };
        Ed_Move(LAYER_UNITS, 0, from, to);
    }
    T_EQ(ed.doc.count, (uint32_t)ED_MAX_HISTORY);
    T_EQ(ed.doc.saved, -1);
    FOR_LOOP(i, ED_MAX_HISTORY) Ed_Undo();
    T_ASSERT(!Ed_CanUndo() && Ed_Dirty());
    T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), 2u); /* the delete is past undo */
    T_EQ(Ed_Pos(LAYER_UNITS, 0)[0], 0.0f);

    TE_RemoveSaved("Maps\\Doc\\Full.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Full.w3m"));
    T_ASSERT(!Ed_Dirty());
    float const from[2] = { 0, 0 }, to[2] = { 1, 0 }, other[2] = { 2, 0 };
    Ed_Move(LAYER_UNITS, 0, from, to);
    T_ASSERT(Ed_Save() && !Ed_Dirty());
    Ed_Undo();
    T_ASSERT(Ed_Dirty());
    Ed_Move(LAYER_UNITS, 0, from, other); /* the saved state was on the branch this edit ends */
    Ed_Undo();
    T_ASSERT(Ed_Dirty());
    T_EQ(ed.doc.saved, -1);
    ex.Shutdown();
}

/* An edit that is undone saves the map byte for byte; a real edit packs a new archive that holds it, and saving that
 * again without edits writes the same bytes. */
TEST(editor, saves_edits_and_an_undone_edit_as_read) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\RoC.w3m"));
    float const from[2] = { Ed_Pos(LAYER_DOODADS, 0)[0], Ed_Pos(LAYER_DOODADS, 0)[1] };
    float const to[2] = { from[0] + 128, from[1] + 64 };
    Ed_Move(LAYER_DOODADS, 0, from, to);
    Ed_Undo();
    TE_RemoveSaved("Maps\\Doc\\Undone.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Undone.w3m"));
    T_ASSERT(TE_SameAs("Maps\\Doc\\Undone.w3m", "Maps\\Codec\\RoC.w3m"));

    Ed_Redo();
    T_ASSERT(Ed_Dirty());
    T_ASSERT(Ed_Save()); /* the document is now the file Save As wrote */
    T_ASSERT(!Ed_Dirty());
    uint32_t size = 0, again = 0;
    uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Undone.w3m", &size);
    T_NOT_NULL(saved);
    if (!saved) {
        ex.Shutdown();
        return;
    }
    T_ASSERT(!TE_SameAs("Maps\\Doc\\Undone.w3m", "Maps\\Codec\\RoC.w3m"));
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(W3Map_Open(&doc, saved, size, err, sizeof(err)));
    W3Map_Decode(&doc);
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo");
    w3MapFile_t const *units = W3Map_Find(&doc, "war3mapUnits.doo");
    T_ASSERT(doo && doo->data && units && units->data);
    if (doo && doo->data) {
        dooFile_t const *file = doo->data;
        T_EQ(ARRAY_COUNT(file->doodads), 3u);
        T_ASSERT(file->doodads[0].pos[0] == to[0] && file->doodads[0].pos[1] == to[1]);
    }
    if (units && units->data) T_EQ(ARRAY_COUNT(((unitsFile_t const *)units->data)->units), 6u);
    W3Map_Free(&doc);

    T_ASSERT(Ed_Save());
    uint8_t *second = TE_ReadSaved("Maps\\Doc\\Undone.w3m", &again);
    T_ASSERT(second && again == size && !memcmp(second, saved, size));
    free(second);
    free(saved);
    ex.Shutdown();
}

/* The mouse drags a doodad's marker to where the pointer lets go; Ctrl+Z puts it back, Ctrl+Y moves it again. */
static struct { float from[2], to[2]; } te_drag;

static void TE_StepDrag(void) {
    struct nk_vec2 p;
    float const *pos = ed.doc.open ? Ed_Pos(LAYER_DOODADS, 0) : NULL;
    switch (te.stage) {
    case 0:
        if (!pos || !Ed_Project(pos[0], pos[1], 0, &p)) break;
        te_drag.from[0] = pos[0], te_drag.from[1] = pos[1];
        T_ASSERT(TE_Shown(LAYER_DOODADS, 0));
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 1:
        T_EQ(ed.drag, DRAG_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 0);
        T_ASSERT(TE_Selected(LAYER_DOODADS, 0) && !TE_Selected(LAYER_DOODADS, 1));
        TE_Move(te.mx + 60, te.my + 30), te.stage++;
        break;
    case 2:
        T_ASSERT(pos[0] != te_drag.from[0] && pos[1] != te_drag.from[1]);
        T_EQ(ed.doc.count, 0u); /* the move joins the history when the button goes up */
        TE_Up(), te.stage++;
        break;
    case 3:
        te_drag.to[0] = pos[0], te_drag.to[1] = pos[1];
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(TE_Shown(LAYER_DOODADS, 0)); /* drawn where the pointer let go */
        T_ASSERT(TE_Drawn("Maps\\Codec\\RoC.w3m *   Doodads-R: 3   Einheiten-R: 6"));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 4:
        T_ASSERT(pos[0] == te_drag.from[0] && pos[1] == te_drag.from[1] && !Ed_Dirty());
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        T_ASSERT(pos[0] == te_drag.to[0] && pos[1] == te_drag.to[1]);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 6: TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break; /* nothing to ask: the edit is undone */
    }
}

TEST(editor, drags_a_marker_and_undoes_it_with_keys) {
    TE_Begin(TE_StepDrag);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 7u);
}

/* The View menu, its items World Editor's strings: pathing on adds tinted runs, regions off takes their outlines and
 * names away, doodads off their markers. The Reign of Chaos fixture has no WESTRING_MENU_REGIONS: its item is the key. */
static uint32_t te_path_runs;

static void TE_StepLayers(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(TE_ShownCount(LAYER_DOODADS), 3u);
        T_EQ(TE_ShownCount(LAYER_UNITS), 6u);
        T_EQ(te.fills, 2u);
        T_EQ(te.strokes, 2u);
        T_ASSERT(TE_Find("Region 000") && TE_Find("Region 001"));
        T_ASSERT(TE_Click("Ansicht-R"));
        te.stage++;
        break;
    case 1: if (TE_Click("Wege & Pfade-R")) te.stage++; break; /* && in the file is one & */
    case 2:
        T_ASSERT(te.fills > 2u);
        te_path_runs = te.fills - 2;
        T_ASSERT(TE_Click("WESTRING_MENU_REGIONS"));
        te.stage++;
        break;
    case 3:
        T_EQ(te.fills, te_path_runs);
        T_EQ(te.strokes, 0u);
        T_ASSERT(!TE_Find("Region 000"));
        T_ASSERT(TE_Click("Doodads-R"));
        te.stage++;
        break;
    case 4:
        T_EQ(TE_ShownCount(LAYER_DOODADS), 0u);
        T_EQ(TE_ShownCount(LAYER_UNITS), 6u);
        T_ASSERT(TE_Click("Wege & Pfade-R"));
        te.stage++;
        break;
    case 5:
        T_EQ(te.fills, 0u);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, view_menu_toggles_the_overlays) {
    TE_Begin(TE_StepLayers);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 6u);
}

/* Ctrl+F9 writes the document as Maps\Test\<name> and starts the game on it with the data in use and the edition the
 * map needs; the document keeps its own path. */
static void TE_StepTestPlay(void) {
    if (te.stage == 0 && ed.doc.open) TE_Key(SDLK_F9, KMOD_LCTRL), te.stage++;
    else if (te.stage == 1 && te.starts) {
        T_ASSERT(TE_Drawn("Maps\\Codec\\TFT.w3x   Doodads-R: 3"));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
    }
}

TEST(editor, test_play_starts_the_game_on_a_copy) {
    cstring_t const *args;
    uint32_t count;
    TE_Begin(TE_StepTestPlay);
    TE_RemoveSaved("Maps\\Test\\TFT.w3x");
    TE_Run("Maps\\Codec\\TFT.w3x");
    T_EQ(te.stage, 2u);
    T_EQ(te.starts, 1u);
    T_EQ(te.num_args, 5u);
    T_STREQ(te.args[0], "-data");
    T_STREQ(te.args[1], te.home);
    T_STREQ(te.args[2], "-tft");
    T_STREQ(te.args[3], "+map");
    T_STREQ(te.args[4], "Maps\\Test\\TFT.w3x");
    T_ASSERT(TE_SameAs("Maps\\Test\\TFT.w3x", "Maps\\Codec\\TFT.w3x"));

    /* A .w3x is always The Frozen Throne's; a .w3m plays in the edition the editor runs; no data, no start. */
    GetEditorAPI(&te_import);
    Cvar_Set("data", te.home);
    T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\RoC.w3m", &args, &count));
    T_EQ(count, 5u);
    T_STREQ(args[2], "-roc");
    Cvar_Set("fs_expansion", "1");
    T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\RoC.w3m", &args, &count));
    T_STREQ(args[2], "-tft");
    Cvar_Set("data", "");
    T_ASSERT(!Ed_TestPlayArgs("Maps\\Test\\RoC.w3m", &args, &count));
    Cvar_Set("fs_expansion", "0");
}

/* An edit by mouse and key (select a doodad, Delete), then closing the window asks first, as World Editor asks under
 * its own name: Cancel stays, No quits. */
static void TE_StepAskBeforeQuit(void) {
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !Ed_Project(Ed_Pos(LAYER_DOODADS, 0)[0], Ed_Pos(LAYER_DOODADS, 0)[1], 0, &p)) break;
        TE_Down(p.x, p.y), TE_Up(), te.stage++;
        break;
    case 1:
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 0);
        T_EQ(ed.doc.count, 0u); /* a click that does not move is no edit */
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 2:
        T_ASSERT(TE_Drawn("Maps\\Codec\\RoC.w3m *   Doodads-R: 2   Einheiten-R: 6"));
        TE_Close(), te.stage++;
        break;
    case 3:
        if (!TE_Find("Welt-Editor RoC-Test")) break;
        T_ASSERT(TE_Find("Änderungen speichern in-R Maps\\Codec\\RoC.w3m?") && TE_Find("Ja-R"));
        if (TE_Click("Abbrechen-R")) te.stage++;
        break;
    case 4:
        T_ASSERT(!TE_Find("Welt-Editor RoC-Test") && !ed.quit);
        TE_Close(), te.stage++;
        break;
    case 5: if (TE_Find("Welt-Editor RoC-Test") && TE_Click("Nein-R")) te.stage++; break;
    }
}

TEST(editor, unsaved_changes_ask_before_closing) {
    TE_Begin(TE_StepAskBeforeQuit);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 6u);
}

/* World Editor's strings and layout come from the edition's own archives: in Reign of Chaos War3Local.mpq's strings
 * and War3.mpq's layout; in The Frozen Throne War3xLocal.mpq's strings and War3x.mpq's layout, each replacing the
 * other file whole. A value naming another key is that key's, quotes and & marks go, && is an &, and a key the file
 * lacks shows as itself. */
TEST(editor, world_edit_strings_and_layout_follow_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_STREQ(Ed_Text(S_MENU_FILE), "Datei-R");
    T_STREQ(Ed_Text(S_MENU_OPEN), "Karte öffnen-R ...");
    T_STREQ(Ed_Text(S_MENU_PATHING), "Wege & Pfade-R");
    T_STREQ(Ed_Text(S_MENU_REGIONS), "WESTRING_MENU_REGIONS");
    T_STREQ(Ed_Text(S_TOOLBAR_UNDO), "Rückgängig-R:");
    T_STREQ(Ed_Text(S_HOTKEY_CTRL), "STRG-R+");
    T_STREQ(Ed_Text(S_UNDO_DELETE_UNIT), "Einheiten löschen-R");
    T_ASSERT(ed.lay[LAY_STRING].dlg[0] == 341 && ed.lay[LAY_STRING].dlg[1] == 61); /* not [StringDialogMac]'s */
    T_ASSERT(ed.lay[LAY_STRING].edit_pos[1] == 7 && ed.lay[LAY_STRING].edit_size[0] == 329);
    T_ASSERT(ed.lay[LAY_STRING].msg_inc == 19 && ed.lay[LAY_STRING].msg_size[1] == 17);
    T_ASSERT(ed.lay[LAY_BUTTONS].okc[0] == 71 && ed.lay[LAY_BUTTONS].left[0] == 157 && ed.lay[LAY_BUTTONS].right[1] == 25);
    T_EQ(ed.lay[LAY_LABEL].height, 17);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_STREQ(Ed_Text(S_APPNAME), "Welt-Editor TFT-Test");
    T_STREQ(Ed_Text(S_MENU_FILE), "Datei-X");
    T_STREQ(Ed_Text(S_MENU_REGIONS), "Gebiete-X");
    T_STREQ(Ed_Text(S_MENU_EXIT), "Verlassen-X"); /* not War3x.mpq's base file */
    T_ASSERT(ed.lay[LAY_STRING].dlg[0] == 353 && ed.lay[LAY_STRING].msg_inc == 21);
    T_ASSERT(ed.lay[LAY_BUTTONS].okc[1] == 22 && ed.lay[LAY_BUTTONS].right[0] == 83);
    T_EQ(ed.lay[LAY_LABEL].height, 15);
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* The middle of the nth image (from 0, in drawing order) drawn with the texture whose name ends in suffix, and its
 * alpha (255: drawn as it is, less: faded); 0 when none is drawn. A tile's texture shows on Apply Texture's button,
 * then on the Cliff Type buttons that lay it. */
uint8_t TE_IconN(cstring_t suffix, uint32_t nth, float *x, float *y) {
    FOR_LOOP(t, te.num_textures) {
        size_t const n = strlen(te.textures[t]), k = strlen(suffix);
        if (n < k || strcmp(te.textures[t] + n - k, suffix)) continue;
        FOR_LOOP(i, te.num_images) {
            if (te.images[i].id != (int)t + 1 || nth--) continue;
            *x = te.images[i].rect.x + te.images[i].rect.w / 2, *y = te.images[i].rect.y + te.images[i].rect.h / 2;
            return te.images[i].alpha;
        }
    }
    return 0;
}
uint8_t TE_Icon(cstring_t suffix, float *x, float *y) { return TE_IconN(suffix, 0, x, y); }

/* The document's vertices as file bytes, for comparing after an edit. */
uint8_t *TE_Copy(void) {
    size_t const size = (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize();
    uint8_t *copy = malloc(size);
    if (copy) memcpy(copy, Ed_Verts(), size);
    return copy;
}

/* The document's vertices as TE_Copy kept them. */
void TE_Restore(uint8_t const *copy) {
    memcpy(Ed_Verts(), copy, (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize());
}

/* Vertices whose bytes differ from copy. */
uint32_t TE_Changed(uint8_t const *copy) {
    uint32_t n = 0, sz = Ed_VertSize();
    FOR_LOOP(i, ed.doc.w3e->width * ed.doc.w3e->height) n += memcmp(Ed_Verts() + i * sz, copy + i * sz, sz) != 0;
    return n;
}

/* The renderer's last war3map.w3e is the document's terrain as it is now. */
bool TE_RendererHasDoc(void) {
    uint8_t *out;
    uint32_t size;
    char err[160];
    if (!W3_EncodeFile(W3F_W3E, ed.doc.w3e, &out, &size, err, sizeof(err))) return false;
    bool const same = !strcmp(te.update_name, "war3map.w3e") && size == ARRAY_COUNT(te.update) &&
                      !memcmp(out, te.update, size);
    free(out);
    return same;
}

/* A war3map.wpm cell of the open map. */
uint8_t TE_Cell(uint32_t x, uint32_t y) { return ed.doc.wpm->cells[y * ed.doc.wpm->width + x]; }

/* Rebuilt cells of the pathing map, those not TE_UNSET, in r: x0..x1 by y0..y1 as x0, y0, x1, y1. */
uint32_t TE_Rebuilt(uint32_t const r[4]) {
    uint32_t n = 0;
    for (uint32_t y = r[1]; y <= r[3]; y++) for (uint32_t x = r[0]; x <= r[2]; x++) n += TE_Cell(x, y) != TE_UNSET;
    return n;
}

/* One Raise tick with the smallest round brush at x, y, as one stroke. */
edCmd_t const *TE_Stroke(float x, float y) {
    ed.brush.tool = BRUSH_RAISE, ed.brush.shape = 0, ed.brush.size = 0;
    T_EQ(ed.pal[PAL_SIZE_CIRCLE].rows[0].value, 1u);
    T_ASSERT(Ed_BrushBegin(x, y));
    ed.drag = DRAG_BRUSH; /* as the viewport sets it on the press */
    Ed_EndDrag();
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->kind == CMD_TERRAIN);
    return cmd;
}

/* The toolbar has World Editor's icons from its archives, loaded before the terrain palette's; the Edit menu names the edit Undo would take back and
 * writes keys as World Editor does; a toolbar button shows its string while the pointer rests on it and runs the
 * menu item's action. */
static void TE_StepToolbar(void) {
    static cstring_t const icons[] = { "Editor-Toolbar-OpenMap.blp", "Editor-Toolbar-SaveMap.blp", "Editor-Toolbar-Undo.blp",
                                       "Editor-Toolbar-Redo.blp", "Editor-TestMap.blp" };
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0:
        if (!TE_Drawn("Doodads-R: 3") || !Ed_Project(Ed_Pos(LAYER_DOODADS, 0)[0], Ed_Pos(LAYER_DOODADS, 0)[1], 0, &p))
            break;
        T_ASSERT(TE_Find("Datei-R") && TE_Find("Bearbeiten-R") && TE_Find("Ansicht-R") && !TE_Grey("Datei-R"));
        /* and the terrain palette's: brushes, shapes, both shapes' sizes, Apply Cliff's eight, the map's two tiles,
         * Blight, Boundary and Remove Boundary; its one cliff type lays Ldrt, whose texture the tiles loaded; then the
         * Doodad palette's three categories */
        T_EQ(te.num_textures, 5u + 5 + 2 + 4 + 3 + 8 + 5 + 3);
        T_EQ(te.num_images, 5u + 3 + 8 + 1 + 5 + 2 + 6); /* the palette shows the circle's sizes */
        FOR_LOOP(i, sizeof(icons) / sizeof(*icons)) {
            char path[MAX_PATHLEN];
            snprintf(path, sizeof(path), "ReplaceableTextures\\WorldEditUI\\%s", icons[i]);
            T_STREQ(te.textures[i], path);
        }
        /* nothing to undo or redo yet: those two icons are faded, the others drawn as they are */
        T_EQ(TE_Icon("Editor-Toolbar-OpenMap.blp", &x, &y), 255);
        T_EQ(TE_Icon("Editor-Toolbar-Undo.blp", &x, &y), ED_TOOL_FADE);
        T_EQ(TE_Icon("Editor-Toolbar-Redo.blp", &x, &y), ED_TOOL_FADE);
        TE_Down(p.x, p.y), TE_Up(), te.stage++;
        break;
    case 1: TE_Key(SDLK_DELETE, 0), te.stage++; break;
    case 2: if (TE_Drawn("Doodads-R: 2") && TE_Click("Bearbeiten-R")) te.stage++; break;
    case 3:
        if (!TE_Find("Rückgängig-R: Doodads löschen-R")) break;
        T_ASSERT(TE_Find("STRG-R+Z") && TE_Find("STRG-R+Y") && TE_Find("ENTF-R"));
        T_ASSERT(TE_Grey("Wiederholen-R:") && TE_Grey("STRG-R+Y")); /* nothing to redo: the bare item, greyed */
        T_ASSERT(!TE_Grey("Rückgängig-R: Doodads löschen-R") && !TE_Grey("STRG-R+Z"));
        if (TE_Click("Rückgängig-R: Doodads löschen-R")) te.stage++;
        break;
    case 4:
        if (!TE_Drawn("Doodads-R: 3") || TE_Icon("Editor-Toolbar-Redo.blp", &x, &y) != 255) break;
        T_EQ(TE_Icon("Editor-Toolbar-Undo.blp", &p.x, &p.y), ED_TOOL_FADE); /* the only edit is undone */
        TE_Move(x, y), te.stage++;
        break;
    case 5:
        if (!TE_Find("Wiederholen-R")) break; /* the tooltip */
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 6: if (TE_Drawn("Doodads-R: 2")) TE_Key(SDLK_z, KMOD_LCTRL), te.stage++; break;
    case 7: if (TE_Drawn("Doodads-R: 3")) TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break;
    }
}

TEST(editor, toolbar_and_menus_show_world_editor_data) {
    TE_Begin(TE_StepToolbar);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 8u);
}

/* What each edition's fixture layout puts where: [StringDialog]'s Dlg_Size, [OKCancelButtons]' sizes and places. */
typedef struct {
    cstring_t save_as, ok, cancel, app, yes, no;
    float dlg_w, okc_w, okc_h, left_x, right_x, button_y;
} teEdition_t;

static teEdition_t const te_editions[2] = {
    { "Karte speichern unter-R", "OK-R", "Abbrechen-R", "Welt-Editor RoC-Test", "Ja-R", "Nein-R", 341, 71, 21, 157, 79, 25 },
    { "Karte speichern unter-X", "OK-X", "Abbrechen-X", "Welt-Editor TFT-Test", "Ja-X", "Nein-X", 353, 75, 22, 163, 83, 27 },
};
static uint32_t te_edition;

/* The button labelled label is OKC_Size large with its top left x, y pixels left of and above the lower right of
 * window id's client area: its label is centred on it (Nuklear puts a middle-aligned label's top half the font's
 * height above the middle). */
static void TE_ExpectButton(cstring_t id, cstring_t label, float x, float y) {
    struct nk_window const *win = nk_window_find(&te_nk, id);
    teText_t const *t = TE_Find(label);
    float const b = te_nk.style.window.border, font = te_nk.style.font->height;
    T_ASSERT(win && t);
    if (!win || !t) return;
    T_FEQ(t->rect.x + t->rect.w / 2, win->bounds.x + win->bounds.w - b - x + te_editions[te_edition].okc_w / 2, TE_SLOP);
    T_FEQ(t->rect.y + font / 2, win->bounds.y + win->bounds.h - b - y + te_editions[te_edition].okc_h / 2, TE_SLOP);
}

/* Save As is [StringDialog] as wide as Dlg_Size with OK at Left_Pos and Cancel at Right_Pos; the save-changes question
 * puts Yes as far left of No as OK is of Cancel. */
static void TE_StepLayout(void) {
    teEdition_t const *e = &te_editions[te_edition];
    float const step = e->left_x - e->right_x;
    struct nk_window const *win;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 1:
        if (!TE_Find(e->save_as) || !(win = nk_window_find(&te_nk, "saveas"))) break;
        T_FEQ(win->bounds.w, e->dlg_w + 2 * te_nk.style.window.border, 0.01f);
        TE_ExpectButton("saveas", e->ok, e->left_x, e->button_y);
        TE_ExpectButton("saveas", e->cancel, e->right_x, e->button_y);
        if (TE_Click(e->cancel)) te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_NONE) break;
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Close(), te.stage++;
        break;
    case 3:
        if (!TE_Find(e->app)) break;
        TE_ExpectButton("ask", e->yes, e->left_x + step, e->button_y);
        TE_ExpectButton("ask", e->no, e->left_x, e->button_y);
        TE_ExpectButton("ask", e->cancel, e->right_x, e->button_y);
        if (TE_Click(e->no)) te.stage++;
        break;
    }
}

TEST(editor, dialogs_take_their_places_from_world_edit_layout) {
    te_edition = 0;
    TE_Begin(TE_StepLayout);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 4u);

    te_edition = 1;
    TE_Begin(TE_StepLayout);
    Cvar_Set("fs_expansion", "1");
    TE_Run("Maps\\Codec\\TFT.w3x");
    Cvar_Set("fs_expansion", "0");
    T_EQ(te.stage, 4u);
}

/* Test-play's command line on Windows: quoted the way the C runtime splits it again. */
TEST(editor, command_line_quotes_arguments_for_windows) {
    char line[256];
    cstring_t const argv[] = { "C:\\Program Files\\Open Work Work\\openwarcraft3.exe", "-data", "D:\\Games\\Warcraft III\\",
                               "+map", "Maps\\Test\\My \"Map\".w3x", "", "a\\\\b" };
    cstring_t const tricky[] = { "x\\\"y" };
    T_ASSERT(CL_EditorCommandLine(argv, 7, line, sizeof(line)));
    T_STREQ(line, "\"C:\\Program Files\\Open Work Work\\openwarcraft3.exe\" -data \"D:\\Games\\Warcraft III\\\\\" +map "
                  "\"Maps\\Test\\My \\\"Map\\\".w3x\" \"\" a\\\\b");
    T_ASSERT(CL_EditorCommandLine(tricky, 1, line, sizeof(line)));
    T_STREQ(line, "\"x\\\\\\\"y\"");
    T_ASSERT(!CL_EditorCommandLine(argv, 7, line, 16));
}

/* -editor takes the next argument as its map unless that is another option. */
TEST(editor, args_take_the_map_after_editor) {
    cstring_t map;
    cstring_t const bare[] = { "openwarcraft3", "-editor" };
    cstring_t const option[] = { "openwarcraft3", "-editor", "-tft" };
    cstring_t const set[] = { "openwarcraft3", "-editor", "+set", "data", "D:/Warcraft III" };
    cstring_t const named[] = { "openwarcraft3", "-tft", "-editor", "Maps\\Mine.w3x" };
    cstring_t const play[] = { "openwarcraft3", "-tft", "+map", "Maps\\Mine.w3x" };
    T_ASSERT(CL_EditorArgs(2, bare, &map) && !map);
    T_ASSERT(CL_EditorArgs(3, option, &map) && !map);
    T_ASSERT(CL_EditorArgs(5, set, &map) && !map);
    T_ASSERT(CL_EditorArgs(4, named, &map));
    T_STREQ(map, "Maps\\Mine.w3x");
    T_ASSERT(!CL_EditorArgs(4, play, &map) && !map);
}
