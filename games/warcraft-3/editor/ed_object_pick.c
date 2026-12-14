/*
 * ed_object_pick.c - the Object Editor's asset picker (ed_object_pick.h, docs/editor/asset-picker.md). World Editor
 * 1.29.2 chooses an icon in [IconDialog], a category drop-down over an icon drop-down of 400 by 85 pixels, and types
 * every other path by hand. Here, as in UE5's asset picker and Unity's object picker, a field of type icon or model
 * opens one dialog: the map's imported files or the game data's, a filter, the icons as pictures, and the path field,
 * which still takes any path. A model list picks in the models' list, a click adding a model or taking it away; a
 * sound label picks among the UI\SoundInfo tables' labels, with the Sound Editor's Play and Stop. The game data's files are what the mounted archives hold under the kind's folders
 * (ed.ei.FS_FindFiles), listed the first time, with World Editor's own extras ([ExtraIcons], [ExtraModels]) first
 * and named by their strings. Design: docs/editor/asset-picker.md names the game-design references it follows.
 */
#include "ed_object_pick.h"
#include "ed_object_pickcat.h"
#include "ed_model_view.h"
#include "ed_mapscript.h"
#include "ed_ownstr.h"
#include "ed_sound.h"
#include "editor/edp.h"
#include "games/warcraft-3/common/w3_imports.h"
#include <stdlib.h>

#define ED_PICK_W 640.0f    // pixels; the dialog's width: three grid cells and the list's scroll bar
#define ED_PICK_H 480.0f    // pixels; its height: about ten rows of icons under the tabs and the filter
#define ED_PICK_PAD 8.0f    // pixels; the margin around and between the dialog's parts
#define ED_PICK_TAB 160.0f  // pixels; a tab's width, room for "Imported" and "Internal" in German
#define ED_PICK_CAT 200.0f  // pixels; the icon categories' drop-down at the tabs' row's end: "Upgrades Type" in German
#define ED_PICK_LABEL 64.0f // pixels; the filter's label before its field
#define ED_PICK_CELL 196.0f // pixels; a grid cell's width: a 32-pixel icon and a name of about 20 characters
#define ED_PICK_ICON 32.0f  // pixels; an icon's side: World Editor's ButtonSize_Medium, which the palettes draw
#define ED_PICK_BAR 16.0f   // pixels; room the list keeps for its scroll bar when it counts its columns
#define ED_PICK_MASKS 2     // folders (or ends) one kind lists from the game data: command and passive buttons
#define ED_PICK_EXTS 2      // file ends one kind takes: .blp and .tga, .mdx and .mdl
#define ED_PICK_VIEW 240.0f // pixels; the model preview's side beside the list, at most the list's height: a third of
                            // the dialog's width, the names keep the rest
#define ED_PICK_GROW 256u   // entries an array starts with and doubles from
#define ED_PICK_ROW 520     // bytes; a row of [ExtraIcons] or [ExtraModels]: "1,<path of 259>,<key of 159>"
#define PKF_GRID 1u         // a kind's entries show as pictures with their names
#define PKF_LIST 2u         // its value is a comma list: a click adds an entry or takes it away
#define PKF_LABELS 4u       // its entries are the labels of the UI\SoundInfo tables: no files, nothing imported

/* The picker's strings: the titles, the tabs and the filter's label, a key of UI\WorldEditStrings.txt each, then
 * the sound picker's title from the editor's own strings (World Editor types a label). */
typedef enum { PX_ICON, PX_MODEL, PX_IMPORTED, PX_INTERNAL, PX_FILTER, PX_SOUND, PX_COUNT } edPickText_t;
static cstring_t const ed_pick_keys[PX_COUNT] = {
    [PX_ICON] = "WESTRING_CHOOSEICON",
    [PX_MODEL] = "WESTRING_CHOOSEMODEL",
    [PX_IMPORTED] = "WESTRING_SNE_IMPORTED",
    [PX_INTERNAL] = "WESTRING_SNE_INTERNAL",
    [PX_FILTER] = "WESTRING_FILTER",
    [PX_SOUND] = "OWWSTRING_CHOOSESOUND",
};

/* The kinds of field the picker takes: its type in the *MetaData.slk tables, the [Extra...] section of
 * UI\WorldEditData.txt, where in the game data its files lie (FS_FindFiles masks), the file ends it takes, and what a
 * value of the game data ends in, as World Editor writes it and the tables hold it (a model's .mdl, the engine reads
 * the .mdx; NULL: the file's own). src: the kind whose lists it shows (a model list a model's); flags: PKF_*. */
typedef enum { PK_ICON, PK_MODEL, PK_MODELS, PK_SOUND, PK_KINDS } edPickKind_t;
static struct {
    cstring_t type, section;
    cstring_t masks[ED_PICK_MASKS], exts[ED_PICK_EXTS], store;
    edPickKind_t src;
    edPickText_t title;
    uint32_t flags;
} const ed_pick_kinds[PK_KINDS] = {
    [PK_ICON] = { "icon", "ExtraIcons", { "ReplaceableTextures\\CommandButtons\\*", "ReplaceableTextures\\PassiveButtons\\*" }, { ".blp", ".tga" }, NULL, PK_ICON, PX_ICON, PKF_GRID },
    [PK_MODEL] = { "model", "ExtraModels", { "*.mdx" }, { ".mdx", ".mdl" }, ".mdl", PK_MODEL, PX_MODEL, 0 },
    [PK_MODELS] = { "modelList", NULL, { NULL }, { ".mdx", ".mdl" }, ".mdl", PK_MODEL, PX_MODEL, PKF_LIST },
    [PK_SOUND] = { "soundLabel", NULL, { NULL }, { NULL }, NULL, PK_SOUND, PX_SOUND, PKF_LABELS },
};

/* An entry: the path a field takes, and the name it shows (NULL for a file: its path's last part, its end cut). One
 * block, the name after the path. */
typedef struct {
    char *path, *name;
} edPickEntry_t;

/* A list of entries, which owns their blocks. */
typedef struct {
    ARRAY(edPickEntry_t, e);
} edPickList_t;

/* An entry the filter keeps: its score, and its place in the list, which orders equal scores. */
typedef struct {
    edPickEntry_t const *e;
    int32_t score;
    uint32_t order;
} edPickHit_t;

static struct {
    char text[PX_COUNT][ED_MAX_STRING];
    edPickList_t extra[PK_KINDS];          /* [ExtraIcons], [ExtraModels]: World Editor's own, by its names */
    edPickList_t files[PK_KINDS];          /* the game data's files, listed when the kind's dialog first opens */
    bool listed[PK_KINDS];
    edPickList_t imports;                  /* the open map's files of the kind, taken again at each Ed_PickList */
    w3JassData_t sounds;                   /* the UI\SoundInfo tables, read with the labels' list, for Play */
    char last[W3O_MAX_VALUE];              /* a model list's entry clicked last, which the preview turns */
    ARRAY(edPickHit_t, hits);              /* Ed_PickList's answer */
    uint32_t cap;                          /* hits' room */
    bool imported, focus;                  /* the tab: the map's files; the filter takes the keyboard next frame */
    char query[ED_MAX_STRING], shown[ED_MAX_STRING + 3]; /* the filter; the filter, tab and category the list last
                                                          * showed */
} edpk;

static int32_t Ed_PickKind(cstring_t type) {
    FOR_LOOP(k, PK_KINDS) if (type && !strcmp(type, ed_pick_kinds[k].type)) return (int32_t)k;
    return -1;
}

bool Ed_PickTakes(cstring_t type) { return Ed_PickKind(type) >= 0; }

static void Ed_PickClear(edPickList_t *l) {
    FOR_LOOP(i, ARRAY_COUNT(l->e)) free(l->e[i].path);
    free(l->e), l->e = NULL, ARRAY_COUNT(l->e) = 0;
}

/* An entry joins a list, which grows ED_PICK_GROW at a time; false, logged, when memory runs out. */
static bool Ed_PickAdd(edPickList_t *l, cstring_t path, cstring_t name) {
    size_t const n = strlen(path) + 1, m = name ? strlen(name) + 1 : 0;
    uint32_t const count = ARRAY_COUNT(l->e);
    char *block = malloc(n + m);
    edPickEntry_t *grown = block && !(count % ED_PICK_GROW) ? realloc(l->e, (count + ED_PICK_GROW) * sizeof(*grown)) : l->e;
    if (!block || !grown) return fprintf(stderr, "editor: out of memory for the asset picker; %s is left out\n", path), free(block), false;
    memcpy(block, path, n);
    if (name) memcpy(block + n, name, m);
    l->e = grown, l->e[count] = (edPickEntry_t){ block, name ? block + n : NULL }, ARRAY_COUNT(l->e) = count + 1;
    return true;
}

static bool Ed_PickEnds(edPickKind_t k, cstring_t path) {
    size_t const n = strlen(path);
    FOR_LOOP(i, ED_PICK_EXTS) {
        cstring_t const ext = ed_pick_kinds[k].exts[i];
        if (ext && n > strlen(ext) && !strcasecmp(path + n - strlen(ext), ext)) return true;
    }
    return false;
}

void Ed_PickFree(void) {
    FOR_LOOP(k, PK_KINDS) {
        Ed_PickClear(&edpk.extra[k]);
        Ed_PickClear(&edpk.files[k]), edpk.listed[k] = false;
    }
    Ed_PickClear(&edpk.imports), Ed_PickCatFree();
    W3_FreeJassData(&edpk.sounds);
    free(edpk.hits), edpk.hits = NULL, ARRAY_COUNT(edpk.hits) = 0, edpk.cap = 0;
}

/* The rows "NN=version,path,WESTRING_KEY" of [ExtraIcons] and [ExtraModels], numbered from 00 until one is missing.
 * The version is the game's that brought the row ("Value 0: Game version in which this data was introduced", the
 * file's own comment): Reign of Chaos lists the rows of 0, The Frozen Throne also those of 1, though War3.mpq holds
 * both. A model's path has no end; it gets the end the tables write. */
void Ed_PickLoad(stbIniCache_t const *data, stbIniCache_t const *strings) {
    uint32_t const tft = (uint32_t)atoi(ed.ei.CvarString("fs_expansion", "0"));
    Ed_PickFree();
    FOR_LOOP(t, PX_SOUND) Ed_Resolve(strings, ed_pick_keys[t], edpk.text[t]);
    Ed_OwnStrings(&ed_pick_keys[PX_SOUND], 1, &edpk.text[PX_SOUND]);
    Ed_PickCatLoad(strings);
    edpk.sounds = (w3JassData_t){ .read = Ed_MapRead, .release = Ed_MapRelease };
    FOR_LOOP(k, data ? PK_KINDS : 0) {
        cstring_t value;
        char row[8], path[W3_IMPORT_PATH], key[ED_MAX_STRING], name[ED_MAX_STRING], full[W3_IMPORT_PATH + 8];
        uint32_t version;
        for (uint32_t i = 0; ed_pick_kinds[k].section && (snprintf(row, sizeof(row), "%02u", i), (value = Stb_IniCacheFind(data, ed_pick_kinds[k].section, row))); i++) {
            if (sscanf(value, "%u , %259[^,] , %159[^\r\n]", &version, path, key) != 3) {
                fprintf(stderr, "editor: UI\\WorldEditData.txt's row %s of [%s] is not flag,path,KEY: %s\n", row, ed_pick_kinds[k].section, value);
                continue;
            }
            if (version > tft) continue; /* a row of The Frozen Throne in Reign of Chaos */
            Ed_Resolve(strings, key, name);
            snprintf(full, sizeof(full), "%s%s", path, ed_pick_kinds[k].store && !Ed_PickEnds((edPickKind_t)k, path) ? ed_pick_kinds[k].store : "");
            Ed_PickAdd(&edpk.extra[k], full, name);
        }
        if (ed_pick_kinds[k].section && !ARRAY_COUNT(edpk.extra[k].e)) fprintf(stderr, "editor: UI\\WorldEditData.txt has no rows in [%s]\n", ed_pick_kinds[k].section);
    }
}

/* FS_FindFiles' callback: a game file of the kind, its end the one the tables write. A model's portrait is left out:
 * the game finds it by the model's own name with _Portrait, so no field names one. */
static void Ed_PickFound(cstring_t path, void *user) {
    edPickKind_t const k = (edPickKind_t)(uintptr_t)user;
    size_t const n = strlen(path);
    char kept[W3_IMPORT_PATH];
    if (!Ed_PickEnds(k, path) || n >= sizeof(kept) || (k == PK_MODEL && n > 13 && !strncasecmp(path + n - 13, "_portrait.mdx", 13)))
        return;
    snprintf(kept, sizeof(kept), "%s", path);
    if (ed_pick_kinds[k].store) memcpy(kept + n - strlen(ed_pick_kinds[k].store), ed_pick_kinds[k].store, strlen(ed_pick_kinds[k].store));
    Ed_PickAdd(&edpk.files[k], kept, NULL);
}

/* The open map's imported files of the kind, by their archive paths. */
static void Ed_PickImports(edPickKind_t k) {
    impFile_t const *imp = ed.doc.open ? W3_Imports(&ed.doc.map) : NULL;
    char path[W3_IMPORT_PATH];
    Ed_PickClear(&edpk.imports);
    FOR_LOOP(i, imp ? ARRAY_COUNT(imp->files) : 0)
        if (W3_ImportName(&imp->files[i], path, sizeof(path)), Ed_PickEnds(k, path)) Ed_PickAdd(&edpk.imports, path, NULL);
}

/* The UI\SoundInfo row of a label, the first table's that has it; NULL when none does. */
static w3SoundRow_t const *Ed_PickSound(cstring_t label) {
    FOR_LOOP(t, W3_SOUND_TABLES) FOR_LOOP(r, edpk.sounds.counts[t])
        if (edpk.sounds.rows[t][r].label && !strcmp(edpk.sounds.rows[t][r].label, label)) return &edpk.sounds.rows[t][r];
    return NULL;
}

/* The labels of the UI\SoundInfo tables the map script's sounds take theirs from (w3_jassdata.c), each once, named by
 * themselves; read as the game reads them, the map's own tables first. */
static void Ed_PickLabels(void) {
    W3_LoadJassData(&edpk.sounds);
    FOR_LOOP(t, W3_SOUND_TABLES) FOR_LOOP(r, edpk.sounds.counts[t]) {
        w3SoundRow_t const *row = &edpk.sounds.rows[t][r];
        if (row->label && *row->label && Ed_PickSound(row->label) == row) Ed_PickAdd(&edpk.files[PK_SOUND], row->label, row->label);
    }
}

/* A label's first file, its folder before it; false, logged, when no table lists the label, the row has no file or
 * the folder and file do not fit `out`. */
static bool Ed_PickSoundFile(cstring_t label, char *out, size_t size) {
    w3SoundRow_t const *row = Ed_PickSound(label);
    char file[W3_IMPORT_PATH];
    if (!row || !row->files || sscanf(row->files, " %259[^,]", file) != 1)
        return fprintf(stderr, "editor: no UI\\SoundInfo table lists a file for the sound %s\n", label), false;
    size_t const n = row->dir ? strlen(row->dir) : 0;
    int const len = snprintf(out, size, "%s%s%s", n ? row->dir : "", n && row->dir[n - 1] != '\\' ? "\\" : "", file);
    if (len < 0 || (size_t)len >= size)
        return fprintf(stderr, "editor: the sound %s's path %s is too long to play\n", label, file), false;
    return true;
}

/* Where a model list holds an entry, the length of the list's part before it; -1 when it holds none. */
static int32_t Ed_PickAt(cstring_t list, cstring_t path) {
    size_t const n = strlen(path);
    for (cstring_t p = list; *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : p + strlen(p))
        if (!strncasecmp(p, path, n) && (p[n] == ',' || !p[n])) return (int32_t)(p - list);
    return -1;
}

/* A click in a model list: the entry goes when the list holds it and joins its end when not; the list stays as it
 * is, logged, when the entry does not fit in it. */
static void Ed_PickToggle(char *list, size_t size, cstring_t path) {
    int32_t const at = Ed_PickAt(list, path);
    size_t const n = strlen(path), len = strlen(list);
    if (at >= 0) {
        char *end = list + at + n;
        memmove(list + at, *end ? end + 1 : end, strlen(*end ? end + 1 : end) + 1);
        size_t const left = strlen(list);
        if (left && list[left - 1] == ',') list[left - 1] = '\0'; /* the last entry left a comma */
        return;
    }
    if (len + n + 2 > size) return (void)fprintf(stderr, "editor: %s does not fit into the model list %s\n", path, list);
    snprintf(list + len, size - len, "%s%s", len ? "," : "", path);
    snprintf(edpk.last, sizeof(edpk.last), "%s", path);
}

/* The model a model list's preview turns: the entry clicked last while the list still holds it, else its first. */
static cstring_t Ed_PickShown(cstring_t list) {
    static char first[W3O_MAX_VALUE];
    if (edpk.last[0] && Ed_PickAt(list, edpk.last) >= 0) return edpk.last;
    return sscanf(list, " %1023[^,]", first) == 1 ? first : "";
}

/* A file's name: its path's last part without its end. */
static cstring_t Ed_PickBase(cstring_t path, char *out, size_t size) {
    cstring_t const slash = strrchr(path, '\\');
    snprintf(out, size, "%s", slash ? slash + 1 : path);
    char *dot = strrchr(out, '.');
    if (dot) *dot = '\0';
    return out;
}

/* How well an entry fits the filter: its name, and a file's name for one of World Editor's extras too; below 0 when
 * neither fits. A whole path is not scored: every icon's holds the letters of most short queries. */
static int32_t Ed_PickScore(edPickEntry_t const *e, cstring_t query) {
    char base[W3_IMPORT_PATH];
    int32_t const own = Edp_FuzzyScore(query, Ed_PickBase(e->path, base, sizeof(base)));
    return e->name ? MAX(own, Edp_FuzzyScore(query, e->name)) : own;
}

static int Ed_PickOrder(void const *a, void const *b) {
    edPickHit_t const *x = a, *y = b;
    return x->score != y->score ? (y->score > x->score ? 1 : -1) : (x->order > y->order) - (x->order < y->order);
}

static void Ed_PickKeep(edPickEntry_t const *e, cstring_t query) {
    int32_t const score = Ed_PickScore(e, query);
    if (score < 0) return;
    if (ARRAY_COUNT(edpk.hits) == edpk.cap) {
        edPickHit_t *grown = realloc(edpk.hits, (edpk.cap + ED_PICK_GROW) * sizeof(*grown));
        if (!grown) return (void)fprintf(stderr, "editor: out of memory for the asset picker's list; %s is left out\n", e->path);
        edpk.hits = grown, edpk.cap += ED_PICK_GROW;
    }
    edpk.hits[ARRAY_COUNT(edpk.hits)] = (edPickHit_t){ e, score, ARRAY_COUNT(edpk.hits) };
    ARRAY_COUNT(edpk.hits)++;
}

uint32_t Ed_PickList(cstring_t type, bool imported, cstring_t query) {
    int32_t const kind = Ed_PickKind(type), k = kind < 0 ? kind : (int32_t)ed_pick_kinds[kind].src;
    ARRAY_COUNT(edpk.hits) = 0;
    if (k < 0 || (imported && (ed_pick_kinds[k].flags & PKF_LABELS))) return 0; /* a label names no file of the map */
    if (!imported && !edpk.listed[k]) {
        FOR_LOOP(m, ED_PICK_MASKS) if (ed_pick_kinds[k].masks[m]) ed.ei.FS_FindFiles(ed_pick_kinds[k].masks[m], Ed_PickFound, (void *)(uintptr_t)k);
        if (ed_pick_kinds[k].flags & PKF_LABELS) Ed_PickLabels();
        edpk.listed[k] = true;
    }
    if (imported) {
        Ed_PickImports((edPickKind_t)k);
        FOR_LOOP(i, ARRAY_COUNT(edpk.imports.e)) Ed_PickKeep(&edpk.imports.e[i], query);
    } else {
        /* an icon of the game data shows under the category chosen (ed_object_pickcat.c) */
        FOR_LOOP(i, ARRAY_COUNT(edpk.extra[k].e)) if (k != PK_ICON || Ed_PickCatKeeps(edpk.extra[k].e[i].path)) Ed_PickKeep(&edpk.extra[k].e[i], query);
        FOR_LOOP(i, ARRAY_COUNT(edpk.files[k].e)) if (k != PK_ICON || Ed_PickCatKeeps(edpk.files[k].e[i].path)) Ed_PickKeep(&edpk.files[k].e[i], query);
    }
    if (query && *query) qsort(edpk.hits, ARRAY_COUNT(edpk.hits), sizeof(*edpk.hits), Ed_PickOrder);
    return ARRAY_COUNT(edpk.hits);
}

cstring_t Ed_PickPath(uint32_t i) { return i < ARRAY_COUNT(edpk.hits) ? edpk.hits[i].e->path : ""; }

cstring_t Ed_PickName(uint32_t i) {
    static char base[W3_IMPORT_PATH];
    edPickEntry_t const *e = i < ARRAY_COUNT(edpk.hits) ? edpk.hits[i].e : NULL;
    return !e ? "" : e->name ? e->name : Ed_PickBase(e->path, base, sizeof(base));
}

void Ed_PickOpen(void) {
    edpk.query[0] = edpk.shown[0] = edpk.last[0] = '\0', edpk.focus = true;
    Ed_PickCatSet(0); /* Any: nothing hidden as it opens */
    cstring_t const value = Ed_PickShown(edoe.value); /* a model list's first entry */
    edpk.imported = ed.doc.open && value[0] && W3Map_Find(&ed.doc.map, value); /* the value's own tab */
}

static uint32_t Ed_PickIcon(cstring_t path) { return ed.re->GetTextureGLName(ed.re->LoadTexture(path)); }

/* The list of the tab, filtered: a grid of icons with their names, or a list of names; a click puts the entry's path
 * into the path field, a double click takes it as OK does. Only the rows in view are drawn, so only their textures
 * load. True on a double click. */
static bool Ed_PickRows(edPickKind_t k, w3ObjField_t const *f, float x, float y, float w, float h) {
    struct nk_context *nk = ed.nk;
    struct nk_list_view v;
    uint32_t const n = Ed_PickList(f->type, edpk.imported, edpk.query), flags = ed_pick_kinds[k].flags;
    bool const grid = flags & PKF_GRID, list = flags & PKF_LIST;
    uint32_t const cols = grid ? MAX(1u, (uint32_t)((w - ED_PICK_BAR) / ED_PICK_CELL)) : 1;
    float const rh = grid ? ED_PICK_ICON + 4 : EDP_ROW_H;
    char shown[sizeof(edpk.shown)];
    bool twice = false;
    /* a new filter, tab or category shows its list from the top */
    snprintf(shown, sizeof(shown), "%c%c%s", edpk.imported ? 'I' : 'G', 'a' + (char)Ed_PickCat(), edpk.query);
    if (strcmp(shown, edpk.shown)) nk_group_set_scroll(nk, "objpicklist", 0, 0), memcpy(edpk.shown, shown, sizeof(shown));
    Ed_Put(x, y, w, h);
    if (!nk_list_view_begin(nk, &v, "objpicklist", NK_WINDOW_BORDER, (int)rh, (int)((n + cols - 1) / cols))) return false;
    /* a grid cell is the picture, then the name: Nuklear's selectable with an image puts the picture at the cell's
     * right end for a name on the left, where it read as the next cell's */
    for (int r = v.begin; r < v.end; r++) {
        nk_layout_row_begin(nk, grid ? NK_STATIC : NK_DYNAMIC, rh, (int)(grid ? 2 * cols : 1));
        FOR_LOOP(c, cols) {
            uint32_t const i = (uint32_t)r * cols + c;
            if (i >= n) break;
            cstring_t const path = Ed_PickPath(i);
            bool const sel = list ? Ed_PickAt(edoe.value, path) >= 0 : !strcasecmp(edoe.value, path);
            bool hit = false;
            if (grid) {
                nk_layout_row_push(nk, ED_PICK_ICON + 4);
                hit = nk_widget_is_mouse_clicked(nk, NK_BUTTON_LEFT);
                nk_image(nk, nk_image_id((int)Ed_PickIcon(path)));
            }
            nk_layout_row_push(nk, grid ? ED_PICK_CELL - ED_PICK_ICON - 4 : 1.0f);
            if (nk_select_label(nk, grid ? Ed_PickName(i) : path, NK_TEXT_LEFT, sel) == sel && !hit) continue;
            /* a model list's double click takes the list as its first click left it: the second does not undo it */
            bool const dbl = nk->input.mouse.buttons[NK_BUTTON_DOUBLE].clicked;
            if (!list) snprintf(edoe.value, sizeof(edoe.value), "%s", path);
            else if (!dbl) Ed_PickToggle(edoe.value, sizeof(edoe.value), path);
            twice |= dbl;
        }
        nk_layout_row_end(nk);
    }
    nk_list_view_end(&v);
    return twice;
}

void Ed_PickDialog(w3ObjField_t const *f) {
    struct nk_context *nk = ed.nk;
    edPickKind_t const k = (edPickKind_t)MAX(Ed_PickKind(f->type), 0);
    edLayout_t const *b = &ed.lay[LAY_BUTTONS];
    float const w = MIN(ED_PICK_W, (float)ed.window.width - 2 * ED_PICK_PAD), h = MIN(ED_PICK_H, (float)ed.window.height - 4 * EDP_ROW_H);
    float const fw = w - 2 * ED_PICK_PAD, py = h - (float)b->right[1] - ED_PICK_PAD - ED_PICK_ICON, top = 2 * (EDP_ROW_H + ED_PICK_PAD) + ED_PICK_PAD;
    bool const shown = Ed_DialogBegin("objpick", edpk.text[ed_pick_kinds[k].title], w, h);
    if (shown) {
        struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
        bool const labels = ed_pick_kinds[k].flags & PKF_LABELS, grid = ed_pick_kinds[k].flags & PKF_GRID;
        char file[W3_IMPORT_PATH];
        /* the tabs, or for a label, which names no file of the map, the Sound Editor's Play and Stop */
        FOR_LOOP(t, 2) {
            Ed_Put(ED_PICK_PAD + (float)t * ED_PICK_TAB, ED_PICK_PAD, ED_PICK_TAB, EDP_ROW_H);
            if (labels && nk_button_label(nk, edsn.text[t ? SK_STOP : SK_PLAY])) {
                if (t) ed.ei.StopSounds();
                else if (Ed_PickSoundFile(edoe.value, file, sizeof(file))) ed.ei.PlaySound(file);
            } else if (!labels && nk_select_label(nk, edpk.text[t ? PX_INTERNAL : PX_IMPORTED], NK_TEXT_CENTERED, edpk.imported == !t))
                edpk.imported = !t;
        }
        /* the game data's icons by category, at the tabs' row's end; the map's imports have none */
        if (grid && !edpk.imported) Ed_PickCatCombo(w - ED_PICK_PAD - ED_PICK_CAT, ED_PICK_PAD, ED_PICK_CAT);
        Ed_Put(ED_PICK_PAD, 2 * ED_PICK_PAD + EDP_ROW_H, ED_PICK_LABEL, EDP_ROW_H), nk_label(nk, edpk.text[PX_FILTER], NK_TEXT_LEFT);
        /* the filter takes the keyboard as the dialog opens, not in the frame of the press that opened it */
        if (edpk.focus && !(left->clicked && left->down)) nk_edit_focus(nk, NK_EDIT_FIELD), edpk.focus = edoe.focus = false;
        Ed_Put(ED_PICK_PAD + ED_PICK_LABEL, 2 * ED_PICK_PAD + EDP_ROW_H, fw - ED_PICK_LABEL, EDP_ROW_H);
        nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edpk.query, sizeof(edpk.query), NULL);
        /* a model turns beside the list, the value as it stands (ed_model_view.c) */
        float const lh = py - ED_PICK_PAD - top, side = ed_pick_kinds[k].src == PK_MODEL ? MIN(ED_PICK_VIEW, lh) : 0;
        bool const twice = Ed_PickRows(k, f, ED_PICK_PAD, top, side ? fw - side - ED_PICK_PAD : fw, lh);
        struct nk_rect view;
        if (side) Ed_Put(w - ED_PICK_PAD - side, top, side, side);
        if (side && nk_widget(&view, nk)) Ed_ModelView(ED_MV_PICKER, Ed_PickShown(edoe.value), view);
        /* the value as it stands, its picture beside it, and its field, which takes any path */
        float const tx = grid ? ED_PICK_ICON + ED_PICK_PAD : 0;
        if (grid) Ed_Put(ED_PICK_PAD, py, ED_PICK_ICON, ED_PICK_ICON), nk_image(nk, nk_image_id((int)Ed_PickIcon(edoe.value)));
        Ed_Put(ED_PICK_PAD + tx, py + (ED_PICK_ICON - EDP_ROW_H) / 2, fw - tx, EDP_ROW_H);
        nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edoe.value, sizeof(edoe.value), NULL);
        int const hit = twice ? 0 : Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        char was[W3O_MAX_VALUE];
        edObj_t const *o = &edoe.objs[edoe.sel];
        if (hit == 0) {
            if (!Ed_ObjValue(o, f, edoe.level, was, sizeof(was)) || strcmp(was, edoe.value)) Ed_ObjSet(o, f, edoe.level, edoe.value, false);
            Ed_ObjClose();
        } else if (hit == 1) Ed_ObjClose();
    }
    Ed_DialogEnd(shown);
}
