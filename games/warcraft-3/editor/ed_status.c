/*
 * ed_status.c - the status bar's line about the pointer, the tool and the selection (docs/editor/shell.md): the
 * ground point under the pointer in world units and the cliff level of the vertex nearest it, the chosen brush or
 * the object a click places by the name its palette button shows, and the selected object's name. The words are
 * World Editor's strings. TODO: World Editor 1.29.2's status bar is its code's; which parts it shows, in which order
 * and form, is not compared.
 */
#include "ed_doodad.h"
#include "ed_status.h"
#include "ed_unit.h"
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
