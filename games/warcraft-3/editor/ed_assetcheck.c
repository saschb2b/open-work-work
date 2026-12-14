/*
 * ed_assetcheck.c - broken asset paths (docs/editor/asset-check.md). World Editor 1.29.2 takes any path a field is
 * given and shows nothing amiss until the map plays with a missing model or a checkered icon. Here a path that neither
 * the open map (imports not yet saved among its files, through the overlay of ed_assets.c) nor the game data holds is
 * drawn red with "(not found)" in the Object Editor; Check Map Assets lists every such path the map itself writes
 * (its object data, sounds and loading screen) as a Console row that opens its place, and notes the imports nothing
 * names; a placed type that shows InvalidModel says so in the Console with a link to its object. The texts are the
 * editor's own (UI\OpenWorkWorkEditStrings.txt), as World Editor has none.
 */
#include "ed_assetcheck.h"
#include "ed_ai.h"
#include "ed_console.h"
#include "ed_fit.h"
#include "ed_import.h"
#include "ed_import_uses.h"
#include "ed_module.h"
#include "ed_object.h"
#include "ed_ownstr.h"
#include "ed_search.h"
#include "ed_sound.h"
#include "ed_workspace.h"
#include "editor/edp_cmd.h"
#include "editor/edp_theme.h"
#include "editor/edp_ui.h"

#define ED_AC_CACHE 64 // paths whose lookup is kept between frames: more than the path fields of one object, so the
                       // Object Editor's list reads none of them again while it is drawn
#define ED_AC_ROWS 16  // newest Console rows an InvalidModel report is compared with, so a type resolved again (after
                       // every import) is not reported again and again

/* The texts, keys of UI\OpenWorkWorkEditStrings.txt. */
typedef enum { AC_MENU, AC_BROKEN, AC_UNUSED, AC_INVALID, AC_CLEAN, AC_DONE, AC_MARK, AC_TIP, AC_COUNT } edAcString_t;

static cstring_t const ed_ac_keys[AC_COUNT] = {
    [AC_MENU] = "OWWSTRING_ASSETCHECK",
    [AC_BROKEN] = "OWWSTRING_ASSETCHECK_BROKEN",
    [AC_UNUSED] = "OWWSTRING_ASSETCHECK_UNUSED",
    [AC_INVALID] = "OWWSTRING_ASSETCHECK_INVALID",
    [AC_CLEAN] = "OWWSTRING_ASSETCHECK_CLEAN",
    [AC_DONE] = "OWWSTRING_ASSETCHECK_DONE",
    [AC_MARK] = "OWWSTRING_ASSETCHECK_MARK",
    [AC_TIP] = "OWWSTRING_ASSETCHECK_TIP",
};

/* The metadata types whose values are paths of files the game loads. */
static cstring_t const ed_ac_types[] = { "icon", "model", "modelList" };

/* The kind of object each model table's types are, for an InvalidModel row's link. */
static w3ObjKind_t const ed_ac_kinds[W3_MODEL_TABLES] = {
    [W3_MODEL_DOODADS] = W3O_DOODADS,
    [W3_MODEL_DESTRUCTS] = W3O_DESTS,
    [W3_MODEL_UNITS] = W3O_UNITS,
    [W3_MODEL_ITEMS] = W3O_ITEMS,
};

static struct {
    char text[AC_COUNT][ED_MAX_STRING];
    bool read;
    struct { PATHSTR path; bool found; } cache[ED_AC_CACHE];
    uint32_t next, broken;
} edac;

static void Ed_AcRead(void) {
    if (!edac.read) Ed_OwnStrings(ed_ac_keys, AC_COUNT, edac.text), edac.read = true;
}

void Ed_AssetCheckForget(void) { memset(edac.cache, 0, sizeof(edac.cache)), edac.next = 0; }

static bool Ed_AcPathType(cstring_t type) {
    FOR_LOOP(i, sizeof(ed_ac_types) / sizeof(*ed_ac_types)) if (type && !strcmp(type, ed_ac_types[i])) return true;
    return false;
}

/* Whether the map or the game data holds a file (one read through the overlay, kept in the cache). */
static bool Ed_AcExists(cstring_t path) {
    void *buf;
    FOR_LOOP(i, ED_AC_CACHE) if (edac.cache[i].path[0] && !strcasecmp(edac.cache[i].path, path)) return edac.cache[i].found;
    int const size = ed.ei.FS_ReadFile(path, &buf);
    if (size >= 0) ed.ei.FS_FreeFile(buf);
    snprintf(edac.cache[edac.next].path, sizeof(PATHSTR), "%s", path), edac.cache[edac.next].found = size >= 0;
    edac.next = (edac.next + 1) % ED_AC_CACHE;
    return size >= 0;
}

void Ed_AssetFile(cstring_t path, size_t n, char *out, size_t size) {
    size_t base = n;
    while (base && !strchr("\\/", path[base - 1])) base--;
    bool const mdl = n > 4 && !strncasecmp(path + n - 4, ".mdl", 4), bare = !memchr(path + base, '.', n - base);
    snprintf(out, size, "%.*s%s", (int)(mdl ? n - 4 : n), path, mdl || bare ? ".mdx" : "");
}

/* Whether n bytes of a path name a file: a model's .mdl or one without an end as the .mdx the engine reads. */
static bool Ed_AcFound(cstring_t path, size_t n) {
    PATHSTR file;
    if (!n || (n == 1 && path[0] == '_')) return true; /* World Editor's "_": nothing */
    Ed_AssetFile(path, n, file, sizeof(file));
    return Ed_AcExists(file);
}

bool Ed_AssetBroken(cstring_t type, cstring_t value) {
    if (!Ed_AcPathType(type) || !value) return false;
    for (cstring_t at = value; at; at = strchr(at, ',') ? strchr(at, ',') + 1 : NULL)
        if (!Ed_AcFound(at, strcspn(at, ","))) return true;
    return false;
}

struct nk_color Ed_AssetTint(cstring_t type, cstring_t value, struct nk_color color, char *out, size_t size) {
    bool const broken = Ed_AssetBroken(type, value);
    Ed_AcRead();
    snprintf(out, size, "%s%s%s", value, broken ? " " : "", broken ? edac.text[AC_MARK] : "");
    if (broken && ed.dialog == DLG_NONE && nk_widget_is_hovered(ed.nk)) Ed_Tooltip(edac.text[AC_TIP]);
    return broken ? Edp_Theme()->danger : color;
}

/* A broken path's row: the use named as Find Uses names it, the path, a link to its place. */
static void Ed_AcBroken(w3ImportUse_t const *use, cstring_t path) {
    char what[ED_CONSOLE_LINE], row[ED_CONSOLE_LINE];
    Ed_ImportUseText(use, what, sizeof(what));
    Ed_ModFormat(row, sizeof(row), edac.text[AC_BROKEN], (edArg_t[]){ { 's', 0, what }, { 's', 0, path } }, 2);
    Ed_ImportUseRow(EDP_TOAST_WARNING, row, use);
    edac.broken++;
}

/* Each element of the map's object data text values of a path type that names no file. */
static void Ed_AcObjects(void) {
    char path[W3O_MAX_VALUE];
    FOR_LOOP(k, edoe.loaded ? W3O_KINDS : 0) {
        objFile_t const *obj = Ed_ObjFile((w3ObjKind_t)k);
        FOR_LOOP(r, obj ? ARRAY_COUNT(obj->original) + ARRAY_COUNT(obj->custom) : 0) {
            bool const custom = r >= ARRAY_COUNT(obj->original);
            objRecord_t const *rec = custom ? &obj->custom[r - ARRAY_COUNT(obj->original)] : &obj->original[r];
            FOR_EACH_ARRAY(objSet_t, set, rec->sets) FOR_EACH_ARRAY(objMod_t, mod, set->mods) {
                w3ObjField_t const *f = W3_ObjField(&edoe.data[k], mod->id);
                if (mod->type != OBJ_STRING || !mod->value.s || !f || !Ed_AcPathType(f->type)) continue;
                w3ImportUse_t const use = { W3_USE_OBJECT, k, custom ? rec->id : rec->base, rec->base, mod->id, mod->level };
                for (cstring_t at = mod->value.s; at; at = strchr(at, ',') ? strchr(at, ',') + 1 : NULL) {
                    size_t const n = strcspn(at, ",");
                    if (!Ed_AcFound(at, n)) snprintf(path, sizeof(path), "%.*s", (int)n, at), Ed_AcBroken(&use, path);
                }
            }
        }
    }
}

/* The sounds' files and the loading screen's model; then a note for each import nothing names. */
static void Ed_AcFiles(void) {
    w3sFile_t const *w3s = Ed_SoundFile();
    cstring_t const load = ed.doc.w3i ? ed.doc.w3i->loadModel : NULL;
    char name[W3_IMPORT_PATH], row[ED_CONSOLE_LINE];
    FOR_LOOP(i, w3s ? ARRAY_COUNT(w3s->sounds) : 0) {
        cstring_t const path = w3s->sounds[i].path;
        if (path && !Ed_AcExists(path)) Ed_AcBroken(&(w3ImportUse_t){ W3_USE_SOUND, i }, path);
    }
    if (load && !Ed_AcFound(load, strlen(load))) Ed_AcBroken(&(w3ImportUse_t){ W3_USE_LOADSCREEN }, load);
    FOR_LOOP(i, Ed_ImportCount()) {
        Ed_ImportPath(i, name, sizeof(name));
        if (W3_ImportUses(&ed.doc.map, name)) continue;
        Ed_ModFormat(row, sizeof(row), edac.text[AC_UNUSED], (edArg_t[]){ { 's', 0, name } }, 1);
        Ed_ConsoleLog(EDP_TOAST_INFO, row);
    }
}

uint32_t Ed_AssetCheck(void) {
    char done[ED_CONSOLE_LINE];
    if (!ed.doc.open) return 0;
    Ed_AcRead(), Ed_AssetCheckForget();
    edac.broken = 0;
    Ed_AcObjects(), Ed_AcFiles();
    uint32_t const broken = edac.broken;
    Ed_ModFormat(done, sizeof(done), edac.text[broken ? AC_DONE : AC_CLEAN], (edArg_t[]){ { 'd', broken, NULL } }, 1);
    Ed_ConsoleLog(broken ? EDP_TOAST_WARNING : EDP_TOAST_SUCCESS, done);
    Edp_Toast(broken ? EDP_TOAST_WARNING : EDP_TOAST_SUCCESS, done);
    Ed_WorkspaceActivatePanel("wc3.console");
    return broken;
}

/* An InvalidModel row's click: the Object Editor on the type (id a, kind b). */
static bool Ed_AcObject(int32_t a, int32_t b) { return Ed_SearchPickObject((w3ObjKind_t)b, (uint32_t)a); }

void Ed_AssetInvalid(uint32_t id, w3ModelTable_t table, cstring_t path) {
    char name[2 * ED_MAX_STRING], row[ED_CONSOLE_LINE];
    uint32_t const n = Ed_ConsoleCount();
    if (table >= W3_MODEL_TABLES) return;
    Ed_AcRead();
    Ed_ObjName(ed_ac_kinds[table], id, id, name, sizeof(name));
    Ed_ModFormat(row, sizeof(row), edac.text[AC_INVALID], (edArg_t[]){ { 's', 0, name }, { 's', 0, path[0] ? path : "-" } }, 2);
    for (uint32_t i = n > ED_AC_ROWS ? n - ED_AC_ROWS : 0; i < n; i++)
        if (!strcmp(Ed_ConsoleText(i), row)) return;
    Ed_ConsoleLogAt(EDP_TOAST_WARNING, row, edoe.loaded ? Ed_AcObject : NULL, (int32_t)id, (int32_t)ed_ac_kinds[table]);
}

void Ed_AssetCheckMenu(void) {
    Ed_AcRead();
    if (Ed_MenuRow(edac.text[AC_MENU], "", ed.doc.open)) Ed_AssetCheck();
}

static void Ed_AcCmdRun(void *user) { (void)user, Ed_AssetCheck(); }
static bool Ed_AcCmdCan(void *user) { (void)user; return ed.doc.open; }

/* ed_assetcheck: the checks run as from the menu; the reply counts the broken paths. */
static void Ed_AssetCheck_f(void) {
    if (Ed_AINeedMap("ed_assetcheck")) Ed_Reply("assetcheck broken=%u", Ed_AssetCheck());
}

void Ed_AssetCheckInit(void) {
    edpCmd_t cmd = { .id = "assetcheck.run", .category = "Map", .run = Ed_AcCmdRun, .can = Ed_AcCmdCan };
    Ed_AcRead();
    snprintf(cmd.label, sizeof(cmd.label), "%.*s", (int)sizeof(cmd.label) - 1, edac.text[AC_MENU]);
    Edp_CmdRegister(&cmd);
    ed.ei.AddCommand("ed_assetcheck", Ed_AssetCheck_f);
}

void Ed_AssetCheckShutdown(void) { ed.ei.RemoveCommand("ed_assetcheck"); }
