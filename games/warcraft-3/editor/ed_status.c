/*
 * ed_status.c - the status bar's line about the pointer, the tool and the selection (docs/editor/shell.md): the
 * ground point under the pointer in world units and the cliff level of the vertex nearest it, the chosen brush or
 * the object a click places by the name its palette button shows, and the selected object's name. The words are
 * World Editor's strings. TODO: World Editor 1.29.2's status bar is its code's; which parts it shows, in which order
 * and form, is not compared.
 */
#include "ed_agent.h"
#include "ed_chrome.h"
#include "ed_clip.h"
#include "ed_doodad.h"
#include "ed_melee.h"
#include "ed_status.h"
#include "ed_unit.h"
#include "ed_workspace.h"
#include "games/warcraft-3/common/terrain.h"
#include <math.h>
#include <stdarg.h>

enum { ST_POINT, ST_CLIFF, ST_BRUSH, ST_SELECTION, ST_TEXTS };

static cstring_t const ed_status_keys[ST_TEXTS] = {
    [ST_POINT] = "WESTRING_POINT",
    [ST_CLIFF] = "WESTRING_CLIFFLEVEL",
    [ST_BRUSH] = "WESTRING_BRUSH",
    [ST_SELECTION] = "WESTRING_SELECTION",
};

static char ed_status_text[ST_TEXTS][ED_MAX_STRING];

void Ed_LoadStatus(stbIniCache_t const *ini) {
    FOR_LOOP(i, ST_TEXTS) Ed_Resolve(ini, ed_status_keys[i], ed_status_text[i]);
}

/* One more part of the line, three spaces after the one before. */
static void Ed_StatusAdd(char *out, size_t size, cstring_t fmt, ...) {
    size_t const at = strlen(out), gap = at && at + 3 < size ? 3 : 0;
    va_list args;
    memcpy(out + at, "   ", gap);
    va_start(args, fmt);
    vsnprintf(out + at + gap, size - at - gap, fmt, args);
    va_end(args);
}

/* The object a click places, else the chosen brush, by its palette button's text; NULL for neither. A brush that is
 * not a height brush or a ground tile is the row of Apply Cliff or Apply Texture whose value is the brush. */
static cstring_t Ed_StatusTool(void) {
    int32_t const tool = ed.brush.tool;
    edPalette_t const *height = &ed.pal[PAL_HEIGHT], *tex = &ed.pal[PAL_TEXTURE];
    if (edd.object >= 0) return edd.objects[edd.object].name;
    if (edu.object >= 0) return edu.objects[edu.object].b.text;
    if (tool < 0) return NULL;
    if (tool < BRUSH_TILE) return (uint32_t)tool < height->count ? height->rows[tool].text : NULL;
    if (tool == BRUSH_TILE) return ed.brush.ground < tex->count ? tex->rows[ed.brush.ground].text : NULL;
    FOR_LOOP(i, ed.pal[PAL_CLIFF].count) if (ed.pal[PAL_CLIFF].rows[i].value == (uint32_t)tool) return ed.pal[PAL_CLIFF].rows[i].text;
    FOR_LOOP(i, tex->count) if (tex->rows[i].value == (uint32_t)tool) return tex->rows[i].text;
    return NULL;
}

/* The selected object's name: a doodad's or a unit's as its palette lists it (its id where no table has it, as a
 * custom object's), a region's or a camera's own; NULL with nothing selected. */
static cstring_t Ed_StatusSelection(void) {
    static char id[5];
    edList_t const *list = ed.sel.index >= 0 ? Ed_List(ed.sel.layer) : NULL;
    if (!list || (uint32_t)ed.sel.index >= ARRAY_COUNT(list->recs)) return NULL;
    void const *rec = list->recs + (size_t)ed.sel.index * ed_places[ed.sel.layer].size;
    if (ed.sel.layer == LAYER_REGIONS) return ((w3rRegion_t const *)rec)->name;
    if (ed.sel.layer == LAYER_CAMERAS) return ((w3cCamera_t const *)rec)->name;
    uint32_t const type = *(uint32_t const *)rec; /* dooDoodad_t's and dooUnit_t's id come first */
    if (ed.sel.layer == LAYER_DOODADS) FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == type) return o->name;
    if (ed.sel.layer == LAYER_UNITS) FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == type) return o->b.text;
    return memcpy(id, &type, 4), id;
}

void Ed_StatusInfo(char *out, size_t size) {
    w3eFile_t const *w3e = ed.doc.w3e;
    vec3_t hit;
    out[0] = '\0';
    if (!ed.doc.open) return;
    if (ed.over_map && Ed_Trace(ed.pointer.x, ed.pointer.y, &hit)) { /* editor pixels: Ed_Trace scales them */
        long const vx = lroundf((hit.x - w3e->center[0]) / TILE_SIZE), vy = lroundf((hit.y - w3e->center[1]) / TILE_SIZE);
        Ed_StatusAdd(out, size, "%s: (%ld, %ld)", ed_status_text[ST_POINT], lroundf(hit.x), lroundf(hit.y));
        if (vx >= 0 && vy >= 0 && vx < (long)w3e->width && vy < (long)w3e->height)
            Ed_StatusAdd(out, size, "%s: %u", ed_status_text[ST_CLIFF], (unsigned)Ed_Vertex((uint32_t)vx, (uint32_t)vy).level);
    }
    cstring_t const tool = Ed_StatusTool(), sel = Ed_StatusSelection();
    if (tool) Ed_StatusAdd(out, size, "%s: %s", ed_status_text[ST_BRUSH], tool);
    if (sel) Ed_StatusAdd(out, size, "%s: %s", ed_status_text[ST_SELECTION], sel);
}

/* On the left the pointer's point, the tool and the selection in a fixed share of the bar, then what went wrong
 * last; the map, whether it changed, its doodads and units and whether it is a melee map (ed_melee.c) on the right,
 * as wide as its text. */
void Ed_StatusBar(void) {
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
        float const pill = Ed_AgentPillWidth(); /* "AI working..." while a bridge request runs (ed_agent.c) */
        float const left = ed.doc.open ? ED_STATUS_INFO * all : 0;
        float const right = MAX(0.0f, MIN(Ed_TextWidth(doc) + s->spacing.x, all - left - pill - s->spacing.x));
        char cut[sizeof(doc)];
        Ed_StatusInfo(info, sizeof(info));
        nk_fill_rect(nk_window_get_canvas(nk), nk_rect(sr.x, sr.y, sr.w, 1.0f), 0.0f, t->border_subtle);
        /* no cell below 0 and each text cut to its cell with "...": a narrow window once drew the map's text over
         * the line about the selection, cut at a letter (#1343) */
        nk_layout_row(nk, NK_STATIC, sr.h - 6.0f, 4, (float[]){ left, pill, MAX(0.0f, all - left - pill - right - s->spacing.x), right });
        Edp_LabelElided(nk, info, NK_TEXT_LEFT, t->text_muted);
        Ed_AgentPill(nk);
        Edp_LabelElided(nk, Ed_ClipPasting() ? Ed_Text(S_PASTEMODE) : ed.status, NK_TEXT_LEFT, ed.status[0] ? t->warning : t->text);
        cstring_t const shown = Edp_Elide(nk->style.font, doc, nk_widget_bounds(nk).w - 2 * nk->style.text.padding.x, cut, sizeof(cut));
        Ed_ChromeSaved(nk_widget_bounds(nk), shown);
        nk_label_colored(nk, shown, NK_TEXT_RIGHT, t->text_muted);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
}
