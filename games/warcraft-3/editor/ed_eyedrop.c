/*
 * ed_eyedrop.c - Alt+Click viewport eyedropper (docs/editor/ergonomics.md). On the Terrain palette, Alt+Click picks
 * the ground tile under the cursor into Apply Texture (and Alt+Shift+Click picks the cliff type). On any other
 * palette, Alt+Click picks the placed doodad or unit (with its owner) under the cursor into its palette, falling back
 * to picking the ground tile when clicking empty terrain. Status confirmations come from UI\OpenWorkWorkEditStrings.txt.
 */
#include "ed_eyedrop.h"
#include "ed_filter.h"
#include "ed_select.h"
#include "ed_unit.h"
#include "ed_view.h"
#include "ed_workspace.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/war3map_vertices.h"
#include <math.h>

enum { EYEDROP_TILE, EYEDROP_CLIFF, EYEDROP_DOODAD, EYEDROP_UNIT, EYEDROP_COUNT };

static cstring_t const ed_eye_keys[EYEDROP_COUNT] = {
    [EYEDROP_TILE] = "OWWSTRING_EYEDROP_TILE",
    [EYEDROP_CLIFF] = "OWWSTRING_EYEDROP_CLIFF",
    [EYEDROP_DOODAD] = "OWWSTRING_EYEDROP_DOODAD",
    [EYEDROP_UNIT] = "OWWSTRING_EYEDROP_UNIT",
};

static char ed_eye_text[EYEDROP_COUNT][ED_MAX_STRING];
static bool ed_eye_read;

static void Ed_EyeLoad(void) {
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = own && Stb_IniCacheLoadBuffer(&ini, own);
    FOR_LOOP(i, EYEDROP_COUNT) {
        cstring_t const text = ok ? Stb_IniCacheFind(&ini, "OpenWorkWorkEditStrings", ed_eye_keys[i]) : NULL;
        if (!text) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", ed_eye_keys[i]);
        snprintf(ed_eye_text[i], sizeof(ed_eye_text[i]), "%s", text ? text : ed_eye_keys[i]);
    }
    Stb_IniCacheFree(&ini), free(own), ed_eye_read = true;
}

static void Ed_EyeStatus(uint32_t kind, cstring_t name) {
    if (!ed_eye_read) Ed_EyeLoad();
    snprintf(ed.status, sizeof(ed.status), ed_eye_text[kind], name ? name : "");
}

/* Pick the ground tile (or cliff type when cliff is true) at window pixel (x, y). */
static bool Ed_EyeTerrain(float x, float y, bool cliff) {
    vec3_t hit;
    w3eFile_t const *w3e = ed.doc.w3e;
    if (!w3e || !w3e->width || !w3e->height || !Ed_Trace(x, y, &hit)) return false;
    int32_t const vx = MAX(0, MIN((int32_t)w3e->width - 1, (int32_t)lroundf((hit.x - w3e->center[0]) / (float)TILE_SIZE)));
    int32_t const vy = MAX(0, MIN((int32_t)w3e->height - 1, (int32_t)lroundf((hit.y - w3e->center[1]) / (float)TILE_SIZE)));
    uint32_t const stride = w3e->version >= 12 ? W3E_VERTEX_FILE_SIZE_V12 : W3E_VERTEX_FILE_SIZE_V11;
    war3mapVertex_t v;
    W3E_DecodeVertex((uint8_t const *)w3e->verts + ((size_t)vy * w3e->width + (size_t)vx) * stride, w3e->version, &v);
    if (cliff) {
        uint32_t const c = v.cliff;
        if (c >= ed.pal[PAL_CLIFFTYPE].count) return false;
        edd.palette = PALETTE_TERRAIN, edd.object = edu.object = -1, ed.sel.index = -1;
        ed.brush.cliff = c;
        if (ed.brush.tool < BRUSH_DEC_TWO || ed.brush.tool > BRUSH_INC_TWO) ed.brush.tool = BRUSH_INC_ONE;
        Ed_WorkspaceShowPalette();
        Ed_EyeStatus(EYEDROP_CLIFF, ed.pal[PAL_CLIFFTYPE].rows[c].text);
        return true;
    }
    uint32_t const g = v.ground;
    if (g >= ARRAY_COUNT(w3e->grounds) || g >= ed.pal[PAL_TEXTURE].count) return false;
    edd.palette = PALETTE_TERRAIN, edd.object = edu.object = -1, ed.sel.index = -1;
    ed.brush.tool = BRUSH_TILE, ed.brush.ground = g;
    Ed_WorkspaceShowPalette();
    Ed_EyeStatus(EYEDROP_TILE, ed.pal[PAL_TEXTURE].rows[g].text);
    return true;
}

static bool Ed_EyePlacement(edPick_t pick) {
    if (pick.index < 0) return false;
    if (pick.layer == LAYER_DOODADS) {
        dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
        if (!doo || (uint32_t)pick.index >= ARRAY_COUNT(doo->doodads)) return false;
        if (!Ed_DoodadChoose(doo->doodads[pick.index].id)) return false;
        edu.object = -1, Ed_FilterClear(ED_FILTER_DOODAD), Ed_WorkspaceShowPalette();
        Ed_EyeStatus(EYEDROP_DOODAD, edd.object >= 0 ? edd.objects[edd.object].name : "");
        return true;
    }
    if (pick.layer == LAYER_UNITS) {
        unitsFile_t const *uf = ed.doc.place[LAYER_UNITS];
        if (!uf || (uint32_t)pick.index >= ARRAY_COUNT(uf->units)) return false;
        dooUnit_t const *u = &uf->units[pick.index];
        uint32_t owner = edu.owner;
        FOR_LOOP(i, edu.num_owners) if (edu.owners[i].value == u->player) { owner = i; break; }
        if (!Ed_UnitChoose(u->id, owner)) return false;
        Ed_FilterClear(ED_FILTER_UNIT), Ed_WorkspaceShowPalette();
        Ed_EyeStatus(EYEDROP_UNIT, edu.object >= 0 ? edu.objects[edu.object].b.text : "");
        return true;
    }
    return false;
}

bool Ed_EyedropClick(float x, float y, uint16_t mod) {
    if (!ed.doc.open) return false;
    if (edd.palette == PALETTE_TERRAIN) return Ed_EyeTerrain(x, y, (mod & KMOD_SHIFT) != 0);
    if (Ed_EyePlacement(Ed_Pick(x, y))) return true;
    return Ed_EyeTerrain(x, y, (mod & KMOD_SHIFT) != 0);
}
