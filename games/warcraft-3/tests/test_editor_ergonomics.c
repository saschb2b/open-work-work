/*
 * test_editor_ergonomics.c - Mapmaker ergonomics (ed_filter.c, ed_eyedrop.c, ed_viewsel.c,
 * docs/editor/ergonomics.md): palette search by name or 4-char raw ID (with shortcut suppression while typing),
 * Alt+Click viewport eyedropper for terrain tiles, cliff types, placed doodads and placed units (+ owner), and
 * View > View Entire Map. Runs in both Reign of Chaos and The Frozen Throne through test_editor.h.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_filter.h"
#include "games/warcraft-3/editor/ed_unit.h"
#include "games/warcraft-3/editor/ed_view.h"

static struct {
    cstring_t expansion, map;
    char tag;
} const eg_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t eg_ed;
static uint32_t eg_dood_id, eg_unit_id, eg_unit_player, eg_unit_owner;
static float eg_dood_pos[2], eg_unit_pos[2];

static cstring_t EG_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, eg_editions[eg_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

/* Find a placed doodad whose ID is listed in edd.listed so Alt+Click can choose it. */
static bool EG_FindPlacedDoodad(void) {
    dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
    if (!doo) return false;
    FOR_EACH_ARRAY(dooDoodad_t, d, doo->doodads) FOR_EACH_ARRAY(uint32_t, i, edd.listed)
        if (edd.objects[*i].row->id == d->id) {
            eg_dood_id = d->id, eg_dood_pos[0] = d->pos[0], eg_dood_pos[1] = d->pos[1];
            return true;
        }
    return false;
}

/* Find a placed unit whose ID is listed in edu.listed and whose owner is in edu.owners; if the fixture map only
 * places neutral/unlisted owners, place one Footman (hXft) for the last available player owner so Alt+Click can
 * prove both unit and owner sampling. */
static bool EG_FindPlacedUnit(void) {
    unitsFile_t const *uf = ed.doc.place[LAYER_UNITS];
    if (!uf) return false;
    FOR_EACH_ARRAY(dooUnit_t, u, uf->units) FOR_EACH_ARRAY(uint32_t, i, edu.listed)
        if (edu.objects[*i].b.value == u->id) FOR_LOOP(o, edu.num_owners) if (edu.owners[o].value == u->player) {
            eg_unit_id = u->id, eg_unit_player = u->player, eg_unit_owner = o;
            eg_unit_pos[0] = u->pos[0], eg_unit_pos[1] = u->pos[1];
            return true;
        }
    float r[4];
    Ed_MapRect(r);
    uint32_t const owner = edu.num_owners > 1 ? edu.num_owners - 1 : 0;
    if (!Ed_UnitChoose(MAKEFOURCC('h', 'X', 'f', 't'), owner)) return false;
    float const ux = (r[0] + r[2]) * 0.5f + 256.0f, uy = (r[1] + r[3]) * 0.5f;
    if (!Ed_UnitPlaceAt(ux, uy)) return false;
    uf = ed.doc.place[LAYER_UNITS];
    dooUnit_t const *u = &uf->units[ARRAY_COUNT(uf->units) - 1];
    eg_unit_id = u->id, eg_unit_player = u->player, eg_unit_owner = owner;
    eg_unit_pos[0] = u->pos[0], eg_unit_pos[1] = u->pos[1];
    edu.object = -1;
    return true;
}

static bool EG_ClickBox(cstring_t hint) {
    teText_t const *t = TE_Find(hint);
    if (!t) return false;
    TE_Down(t->rect.x + 12, t->rect.y + t->rect.h * 0.5f), te.release = true;
    return true;
}

/* Stages 0-11: Doodad & Unit palette search by raw ID and shortcut suppression while typing. */
static void EG_StepFilter(void) {
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(eg_editions[eg_ed].map)) TE_Key(SDLK_d, 0), te.stage++;
        break;
    case 1:
        if (edd.palette == PALETTE_DOODADS && EG_ClickBox("Filter by name or ID...")) te.stage++;
        break;
    case 2:
        /* Focus is in the Doodad filter box: type raw ID "XNon" and send plain 'u' (must NOT switch to Units!). */
        TE_Type("XNon"), te.stage++;
        break;
    case 3:
        T_ASSERT(Ed_FilterActive(ED_FILTER_DOODAD));
        T_ASSERT(Ed_FilterMatch(ED_FILTER_DOODAD, "Anything", MAKEFOURCC('X', 'N', 'o', 'n')));
        T_ASSERT(!Ed_FilterMatch(ED_FILTER_DOODAD, "Barrel", MAKEFOURCC('X', 'B', 'a', 'r')));
        TE_Key(SDLK_u, 0), te.stage++;
        break;
    case 4:
        T_EQ(edd.palette, PALETTE_DOODADS); /* 'u' was suppressed while typing in the search box */
        te.stage += TE_Click("x");
        break;
    case 5:
        if (Ed_FilterActive(ED_FILTER_DOODAD)) break;
        TE_Key(SDLK_u, 0), te.stage++;
        break;
    case 6:
        if (edd.palette == PALETTE_UNITS && EG_ClickBox("Filter by name or ID...")) te.stage++;
        break;
    case 7:
        TE_Type("hXft"), te.stage++;
        break;
    case 8:
        T_ASSERT(Ed_FilterActive(ED_FILTER_UNIT));
        T_ASSERT(Ed_FilterMatch(ED_FILTER_UNIT, "Footman", MAKEFOURCC('h', 'X', 'f', 't')));
        T_ASSERT(!Ed_FilterMatch(ED_FILTER_UNIT, "Peasant", MAKEFOURCC('h', 'p', 'e', 'a')));
        te.stage += TE_Click("x");
        break;
    case 9:
        if (Ed_FilterActive(ED_FILTER_UNIT)) break;
        T_ASSERT(EG_FindPlacedDoodad());
        T_ASSERT(EG_FindPlacedUnit());
        TE_Key(SDLK_t, 0), te.stage++;
        break;
    }
}

static bool EG_Ground(float x, float y, struct nk_vec2 *out) {
    return Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), out);
}

/* Stages 10-19: Alt+Click eyedropper (tile, cliff, doodad, unit + owner) and View > View Entire Map. */
static void EG_StepEyedropAndView(void) {
    struct nk_vec2 p;
    switch (te.stage) {
    case 10: {
        if (edd.palette != PALETTE_TERRAIN) break;
        float r[4];
        Ed_MapRect(r);
        ed.cam.pos = (vec2_t){ (r[0] + r[2]) * 0.5f, (r[1] + r[3]) * 0.5f };
        ed.brush.tool = -1, te.stage++;
        break;
    }
    case 11: {
        if (!EG_Ground(ed.cam.pos.x, ed.cam.pos.y, &p)) break;
        SDL_SetModState(KMOD_LALT);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    }
    case 12:
        SDL_SetModState(KMOD_NONE);
        T_EQ(ed.brush.tool, BRUSH_TILE);
        T_ASSERT(strstr(ed.status, "Picked tile:") != NULL);
        if (!EG_Ground(ed.cam.pos.x, ed.cam.pos.y, &p)) break;
        SDL_SetModState(KMOD_LALT | KMOD_LSHIFT);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 13:
        SDL_SetModState(KMOD_NONE);
        T_EQ(ed.brush.tool, BRUSH_INC_ONE);
        T_ASSERT(strstr(ed.status, "Picked cliff:") != NULL);
        /* Switch off terrain palette, center on a placed doodad, Alt+Click it. */
        edd.palette = PALETTE_DOODADS, edd.object = -1, ed.brush.tool = -1;
        ed.cam.pos = (vec2_t){ eg_dood_pos[0], eg_dood_pos[1] };
        te.wait = 1, te.stage++;
        break;
    case 14:
        if (!EG_Ground(eg_dood_pos[0], eg_dood_pos[1], &p)) break;
        SDL_SetModState(KMOD_LALT);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 15:
        SDL_SetModState(KMOD_NONE);
        T_EQ(edd.palette, PALETTE_DOODADS);
        T_ASSERT(edd.object >= 0 && edd.objects[edd.object].row->id == eg_dood_id);
        T_ASSERT(strstr(ed.status, "Picked doodad:") != NULL);
        /* Center on a placed unit with a different owner selected first, Alt+Click it -> picks unit AND owner! */
        if (edu.num_owners > 1) edu.owner = (eg_unit_owner + 1) % edu.num_owners;
        ed.cam.pos = (vec2_t){ eg_unit_pos[0], eg_unit_pos[1] };
        te.wait = 1, te.stage++;
        break;
    case 16:
        if (!EG_Ground(eg_unit_pos[0], eg_unit_pos[1], &p)) break;
        SDL_SetModState(KMOD_LALT);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 17:
        SDL_SetModState(KMOD_NONE);
        T_EQ(edd.palette, PALETTE_UNITS);
        T_ASSERT(edu.object >= 0 && edu.objects[edu.object].b.value == eg_unit_id);
        T_EQ(edu.owners[edu.owner].value, eg_unit_player);
        T_ASSERT(strstr(ed.status, "Picked unit:") != NULL);
        /* Move camera off-center and zoomed in, then click View > View Entire Map. */
        ed.cam.pos = (vec2_t){ 0, 0 }, ed.cam.dist = 500.0f;
        te.stage += TE_Click(EG_T("Ansicht-#"));
        break;
    case 18: te.stage += TE_Click(EG_T("Gesamte Karte ansehen-#")); break;
    case 19: {
        float r[4];
        Ed_MapRect(r);
        float const cx = (r[0] + r[2]) * 0.5f, cy = (r[1] + r[3]) * 0.5f;
        T_ASSERT(fabsf(ed.cam.pos.x - cx) < 1.0f && fabsf(ed.cam.pos.y - cy) < 1.0f);
        T_ASSERT(ed.cam.dist > 500.0f);
        float const corners[4][2] = { { r[0], r[1] }, { r[2], r[1] }, { r[2], r[3] }, { r[0], r[3] } };
        FOR_LOOP(c, 4) {
            T_ASSERT(EG_Ground(corners[c][0], corners[c][1], &p));
            T_ASSERT(p.x >= 0.0f && p.x <= (float)ed.window.width);
            T_ASSERT(p.y >= 0.0f && p.y <= (float)ed.window.height);
        }
        while (Ed_CanUndo()) Ed_Undo();
        TE_Close(), te.stage++;
        break;
    }
    }
}

static void EG_Step(void) {
    if (te.stage < 10) EG_StepFilter();
    else EG_StepEyedropAndView();
}

TEST(editor_ergonomics, palette_search_eyedropper_and_view_entire_map) {
    FOR_LOOP(e, 2) {
        eg_ed = e;
        TE_Begin(EG_Step);
        Cvar_Set("fs_expansion", eg_editions[e].expansion);
        TE_Run(eg_editions[e].map);
        SDL_SetModState(KMOD_NONE);
        T_EQ(te.stage, 20u);
    }
    Cvar_Set("fs_expansion", "0");
}
