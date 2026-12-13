/*
 * ed_search.c - Ctrl+K's search everywhere (ed_search.h, docs/editor/search.md). As the palette opens, the open map's
 * searchable things go into one index (the Object Editor's objects of all seven tabs, the placed objects, the
 * triggers and variables); each keystroke then only scores the index with Edp_FuzzyScore, and the platform keeps the
 * best hits of any number (Edp_PaletteAddHit). A pick opens the window that edits the thing: the Object Editor on the
 * object, the Inspector on the placed one with the camera on it, the Trigger Editor on the trigger, its Variables
 * dialog for a variable.
 */
#include "ed_search.h"
#include "ed_start.h"
#include "ed_workspace.h"
#include "ed_object.h"
#include "ed_object_filter.h"
#include "ed_outliner.h"
#include "ed_viewsel.h"
#include "ed_trigger_local.h"
#include "ed_trigvars.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ED_SEARCH_GROW 1024 // index entries allocated first; doubled when a map has more (a retail map's doodads)

/* What a row is. The first seven are the Object Editor's tabs in w3ObjKind_t's order; Ed_SearchObjects counts on it. */
typedef enum {
    SK_UNIT, SK_ITEM, SK_DEST, SK_DOODAD, SK_ABILITY, SK_BUFF, SK_UPGRADE,
    SK_PLACED_UNIT, SK_PLACED_DOODAD, SK_REGION, SK_CAMERA, SK_TRIGGER, SK_CATEGORY, SK_VARIABLE,
    SK_COUNT
} edSearchKind_t;

/* The theme colour a kind's chip is tinted with, as the Outliner tints its layers: types the accent, placed things
 * green, regions and cameras amber, the triggers' things violet. */
typedef enum { ST_ACCENT, ST_SUCCESS, ST_WARNING, ST_VIOLET } edSearchTone_t;

/* Per kind: its chip, its tint, the layer a placed thing is on (-1: none), and what it adds to a match's score, so
 * a thing that is defined once (a type, a trigger) ranks before its many placed copies of the same name. */
static struct {
    cstring_t chip;
    edSearchTone_t tone;
    int32_t layer;
    int32_t bonus;
} const ed_search_kinds[SK_COUNT] = {
    { "Unit type", ST_ACCENT, -1, 4 },
    { "Item type", ST_ACCENT, -1, 4 },
    { "Destructible", ST_ACCENT, -1, 4 },
    { "Doodad type", ST_ACCENT, -1, 4 },
    { "Ability", ST_ACCENT, -1, 4 },
    { "Buff", ST_ACCENT, -1, 4 },
    { "Upgrade", ST_ACCENT, -1, 4 },
    { "Placed", ST_SUCCESS, LAYER_UNITS, 0 },
    { "Placed", ST_SUCCESS, LAYER_DOODADS, 0 },
    { "Region", ST_WARNING, LAYER_REGIONS, 2 },
    { "Camera", ST_WARNING, LAYER_CAMERAS, 2 },
    { "Trigger", ST_VIOLET, -1, 4 },
    { "Category", ST_VIOLET, -1, 3 },
    { "Variable", ST_VIOLET, -1, 4 },
};

/* One searchable thing: its kind, which one (an object's id; else its index in its list: placed records, the
 * triggers' categories, triggers or variables), its name as the palette shows and matches it, and the detail column
 * (an object's id, which a query matches too, a placed thing's Outliner tag, a variable's type). */
typedef struct {
    edSearchKind_t kind;
    uint32_t at;
    edSearchObject_t object;
    char label[EDP_CMD_TEXT_MAX];
    char detail[EDP_CMD_ID_MAX];
} edSearchItem_t;

/* The index of the map as the palette last opened on it; freed at shutdown. full: memory ran out (logged once). */
static struct {
    ARRAY(edSearchItem_t, items);
    uint32_t cap;
    bool full;
} eds;

static edSearchItem_t *Ed_SearchAdd(edSearchKind_t kind, uint32_t at, cstring_t label) {
    if (ARRAY_COUNT(eds.items) == eds.cap) {
        uint32_t const cap = eds.cap ? 2 * eds.cap : ED_SEARCH_GROW;
        edSearchItem_t *grown = eds.full ? NULL : realloc(eds.items, cap * sizeof(*grown));
        if (!grown && !eds.full) fprintf(stderr, "editor: out of memory for the search's %u entries; it finds fewer\n", cap);
        if (!grown) return eds.full = true, NULL;
        eds.items = grown, eds.cap = cap;
    }
    edSearchItem_t *it = &eds.items[ARRAY_COUNT(eds.items)++];
    *it = (edSearchItem_t){ .kind = kind, .at = at };
    snprintf(it->label, sizeof(it->label), "%s", label);
    return it;
}

/* Every tab's objects as the Object Editor lists them, standard and custom, by World Editor's names. The editor
 * lists one tab at a time (Ed_ObjList), so each tab is listed in turn and the window's tab, object and field are put
 * back after. */
static void Ed_SearchObjects(void) {
    if (!Ed_ObjCan()) return;
    w3ObjKind_t const tab = edoe.tab;
    uint32_t const keep = edoe.sel >= 0 && edoe.sel < (int32_t)ARRAY_COUNT(edoe.objs) ? edoe.objs[edoe.sel].id : 0;
    int32_t const field = edoe.field;
    uint32_t const level = edoe.level;
    FOR_LOOP(k, W3O_KINDS) {
        edoe.tab = (w3ObjKind_t)k, edoe.sel = -1, Ed_ObjList();
        FOR_EACH_ARRAY(edObj_t, o, edoe.objs) {
            edSearchItem_t *it = Ed_SearchAdd((edSearchKind_t)(SK_UNIT + k), o->id, o->name);
            if (it) it->object = (edSearchObject_t){ k, o->id, o->base, o->use };
            if (it && o->custom) snprintf(it->detail, sizeof(it->detail), "%.4s of %.4s", (char const *)&o->id, (char const *)&o->base);
            else if (it) snprintf(it->detail, sizeof(it->detail), "%.4s", (char const *)&o->id);
        }
    }
    edoe.tab = tab, edoe.sel = -1, Ed_ObjList();
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].id == keep) edoe.sel = (int32_t)i;
    if (edoe.sel >= 0) edoe.field = field, edoe.level = level;
}

/* The placed units, doodads, regions and cameras by the names the Scene Outliner shows ("Footman (hfoo)"). */
static void Ed_SearchPlaced(void) {
    for (edSearchKind_t k = SK_PLACED_UNIT; k <= SK_CAMERA; k++) {
        edLayer_t const layer = (edLayer_t)ed_search_kinds[k].layer;
        edList_t const *list = Ed_List(layer);
        FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
            char tag[8], label[96];
            Ed_OutFormat(layer, i, tag, label);
            edSearchItem_t *it = Ed_SearchAdd(k, i, label);
            if (it) snprintf(it->detail, sizeof(it->detail), "%s #%u", tag, i);
        }
    }
}

/* The triggers' categories, the triggers (with their category's name) and the global variables (with their type as
 * the Variables dialog names it), read from the document as the Trigger Editor reads them. */
static void Ed_SearchTriggers(void) {
    char type[ED_MAX_STRING];
    if (!Ed_TrigEnsure()) return;
    FOR_LOOP(i, ARRAY_COUNT(edt.t.categories))
        if (edt.t.categories[i].name) Ed_SearchAdd(SK_CATEGORY, i, edt.t.categories[i].name);
    FOR_LOOP(i, ARRAY_COUNT(edt.t.triggers)) {
        wtgTrigger_t const *g = &edt.t.triggers[i];
        edSearchItem_t *it = g->name ? Ed_SearchAdd(SK_TRIGGER, i, g->name) : NULL;
        FOR_EACH_ARRAY(wtgCategory_t, c, edt.t.categories)
            if (it && c->id == g->category && c->name) snprintf(it->detail, sizeof(it->detail), "%s", c->name);
    }
    FOR_LOOP(i, ARRAY_COUNT(edt.t.vars)) {
        wtgVar_t const *v = &edt.t.vars[i];
        edSearchItem_t *it = v->name ? Ed_SearchAdd(SK_VARIABLE, i, v->name) : NULL;
        if (it) snprintf(it->detail, sizeof(it->detail), "%s%s", Ed_TrigTypeName(v->type ? v->type : "", type), v->array ? " []" : "");
    }
}

/* The palette opened: the open map's things into the index, as they are now. */
static void Ed_SearchIndex(void *user) {
    (void)user;
    ARRAY_COUNT(eds.items) = 0, eds.full = false;
    if (!ed.doc.open) return;
    Ed_SearchObjects();
    Ed_SearchPlaced();
    Ed_SearchTriggers();
}

bool Ed_SearchPickObject(w3ObjKind_t kind, uint32_t id) {
    if (!Ed_ObjCan()) return false;
    Ed_ObjTab(kind), Ed_ObjOpen();
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) {
        if (edoe.objs[i].id != id) continue;
        Ed_ObjFilterClear(), Ed_ObjSelect((int32_t)i), Ed_ObjReveal();
        return true;
    }
    fprintf(stderr, "editor: the Object Editor no longer lists %.4s\n", (char const *)&id);
    return false;
}

/* A placed thing chosen as a click on it chooses it, the Inspector showing it and the camera on it. */
static void Ed_SearchPickPlaced(edLayer_t layer, uint32_t index) {
    ed.sel = (edPick_t){ layer, (int32_t)index };
    ed.brush.tool = -1, edd.object = edu.object = -1;
    Ed_WorkspaceActivatePanel("wc3.inspector");
    Ed_CmdViewSelection();
}

/* The Trigger Editor up on a trigger or a category, its category opened and the tree scrolled to it, or with its
 * Variables dialog on the variable. A map whose script is its author's own shows that script as text instead
 * (Ed_TrigOpen says so). */
static void Ed_SearchPickTrigger(edSearchKind_t kind, uint32_t at) {
    if (!Ed_TrigShown()) Ed_CmdScripts();
    if (!Ed_TrigShown()) return;
    edt.focus = true;
    if (kind == SK_VARIABLE) return Ed_TrigVarsChoose(at);
    Ed_TrigReveal(kind == SK_CATEGORY ? ED_TRIG_CATEGORY + (int32_t)at : (int32_t)at);
}

static void Ed_SearchPick(void *user, uint32_t index) {
    (void)user;
    if (index >= ARRAY_COUNT(eds.items)) return;
    edSearchItem_t const *it = &eds.items[index];
    if (it->kind <= SK_UPGRADE) Ed_SearchPickObject((w3ObjKind_t)(it->kind - SK_UNIT), it->at);
    else if (ed_search_kinds[it->kind].layer >= 0) Ed_SearchPickPlaced((edLayer_t)ed_search_kinds[it->kind].layer, it->at);
    else Ed_SearchPickTrigger(it->kind, it->at);
}

static struct nk_color Ed_SearchTint(edSearchTone_t tone) {
    edpTheme_t const *t = Edp_Theme();
    return tone == ST_ACCENT ? t->accent : tone == ST_SUCCESS ? t->success : tone == ST_WARNING ? t->warning
         : Edp_ColorMix(t->accent, t->danger, 0.5f);
}

/* The index scored for the query: a name, or an object's four-letter id ("hfoo"). An empty query lists the commands
 * alone, not every object of the map. */
static void Ed_SearchRun(cstring_t query, edpPaletteHit_t *out, uint32_t *count, uint32_t max, void *user) {
    (void)user;
    if (!query || !*query) return;
    edSearchResults_t results = { out, count, max };
    if (ed.doc.open) Ed_SearchExtras(&results, query);
    FOR_EACH_ARRAY(edSearchItem_t, it, eds.items) {
        int32_t score = Edp_FuzzyScore(query, it->label);
        if (it->kind <= SK_UPGRADE) {
            score = MAX(score, Edp_FuzzyScore(query, it->detail));
            if (edoe.labels[it->kind] && edoe.named[it->kind]) Ed_SearchFields(&results, query, &it->object, it->label);
        }
        if (score < 0) continue;
        edpPaletteHit_t h = { .score = score + ed_search_kinds[it->kind].bonus, .run = Ed_SearchPick,
                              .index = (uint32_t)(it - eds.items), .tint = Ed_SearchTint(ed_search_kinds[it->kind].tone) };
        h.icon = it->kind <= SK_UPGRADE ? EDP_ICON_OBJECT : it->kind <= SK_CAMERA ? EDP_ICON_POINT : EDP_ICON_TEXT;
        snprintf(h.category, sizeof(h.category), "%s", ed_search_kinds[it->kind].chip);
        snprintf(h.label, sizeof(h.label), "%s", it->label);
        snprintf(h.detail, sizeof(h.detail), "%s", it->detail);
        Edp_PaletteAddHit(out, count, max, &h);
    }
}

static bool Ed_SearchHasMap(void *user) { (void)user; return ed.doc.open; }
static void Ed_SearchCmdOpen(void *user) { (void)user, Ed_CmdOpen(); }
static void Ed_SearchCmdSaveAs(void *user) { (void)user, Ed_CmdSaveAs(); }
static void Ed_SearchCmdOpenFile(void *user) { (void)user, Ed_StartPick(); } /* a map anywhere on disk (ed_start.c) */
static bool Ed_SearchPathingOn(void *user) { (void)user; return ed.layers[LAYER_PATHING]; }
static void Ed_SearchCmdPathing(void *user) { (void)user, ed.layers[LAYER_PATHING] = !ed.layers[LAYER_PATHING]; }

void Ed_SearchInit(void) {
    /* World Editor's File menu has Open and Save As; Ctrl+Shift+S is Save As in Unity, Unreal and every Windows
     * program, which World Editor 1.29.2 leaves without a key. Ctrl+O stays the menu's alone (ed_ui.c), as Ctrl+S
     * does for file.save, and P the pathing view's (ed_tools.c): one key, one handler. */
    static edpCmd_t const cmds[] = {
        { "file.open", "File", "Open Map...", 0, 0, false, Ed_SearchCmdOpen },
        { "file.open_file", "File", ED_START_OPENFILE, 0, 0, false, Ed_SearchCmdOpenFile },
        { "file.save_as", "File", "Save Map As...", SDLK_s, KMOD_CTRL | KMOD_SHIFT, false, Ed_SearchCmdSaveAs, Ed_SearchHasMap },
        { "view.pathing", "View", "Toggle Pathing View", 0, 0, false, Ed_SearchCmdPathing, Ed_SearchHasMap, Ed_SearchPathingOn },
    };
    FOR_LOOP(i, sizeof(cmds) / sizeof(*cmds)) Edp_CmdRegister(&cmds[i]);
    Edp_PaletteRegisterProvider(&(edpPaletteProvider_t){ .name = "Map", .search = Ed_SearchRun, .open = Ed_SearchIndex });
}

void Ed_SearchShutdown(void) { free(eds.items), memset(&eds, 0, sizeof(eds)); }
