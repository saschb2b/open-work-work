/*
 * test_editor_height.c - a doodad's height (docs/editor/doodad-height.md, games/warcraft-3/editor/ed_height.c): a
 * move puts a doodad or unit on the ground of its new place, where it kept the z of its old one; Ctrl+Page Up and
 * Ctrl+Page Down raise and lower the selected doodad, which war3map.doo marks with its z flag, a held key being one
 * edit; a raised doodad keeps its height over the ground, or over the water it floats on, when it moves. On the
 * pathing maps of both editions (tools/wc3fixturegen.py): flat ground at 0 but for the vertex at -256 256, one cliff
 * layer (128) up, and water from 128 128 on, 60 over the ground in Reign of Chaos and 28 in The Frozen Throne;
 * doodad 4 XNon floats and has no pathing texture, doodad 2 XBar is a destructable, unit 1 a footman.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_placing.h"

#define TH_FLOAT 4    // war3map.doo index of XNon
#define TH_CRATE 2    // war3map.doo index of XBar
#define TH_UNIT 1     // war3mapUnits.doo index of the footman
#define TH_STEP 8.0f  // world units; ed_height.c's step
#define TH_SLOPE 72.0f // world units; the ground at th_slope: 128 * 0.75 * 0.75 between the cell's vertices
#define TH_STAGES 16  // the stage the step leaves

static struct {
    cstring_t expansion, map, saved;
    float water; /* the water surface over the ground */
} const th_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Height.w3m", 60 },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Height.w3x", 28 },
};

/* Where the test moves things: up the slope beside the raised vertex, back on the flat, into the water. */
static float const th_slope[2] = { -288, 224 }, th_flat[2] = { -320, 128 }, th_water[2] = { 320, 320 };

static struct {
    uint32_t edition;
    dooDoodad_t was; /* XNon as the map opened it */
    float unit[3];
} th;

static dooDoodad_t const *TH_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static void TH_Move(edLayer_t layer, uint32_t i, float const to[2]) { Ed_Move(layer, i, Ed_Pos(layer, i), to); }

/* A Ctrl+Page key as the keyboard sends it: once, then count more times as the held key repeats. */
static void TH_Page(SDL_Keycode sym, uint32_t repeats) {
    FOR_LOOP(i, repeats + 1)
        SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .repeat = i > 0, .keysym = { .sym = sym, .mod = KMOD_LCTRL } } });
    te.wait = 1;
}

/* The saved map's war3map.doo holds XNon raised over the water with its z flag. */
static void TH_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(th_editions[th.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *df = W3Map_Find(&doc, "war3map.doo");
    dooFile_t const *doo = df ? df->data : NULL;
    T_ASSERT(doo && ARRAY_COUNT(doo->doodads) > TH_FLOAT);
    if (doo && ARRAY_COUNT(doo->doodads) > TH_FLOAT) {
        dooDoodad_t const *d = &doo->doodads[TH_FLOAT];
        T_ASSERT(d->pos[2] == th_editions[th.edition].water + 4 * TH_STEP && (d->flags & W3_PLACE_FIXED_Z));
        T_ASSERT(d->pos[0] == th_water[0] && d->pos[1] == th_water[1]);
    }
    W3Map_Free(&doc);
    free(saved);
}

/* XNon moved up the slope stands on the ground there, and Undo and Redo take its z along. Ctrl+Page Up raises it a
 * step and sets its z flag; a second press is a second edit, the held key's repeats join it; Ctrl+Page Down lowers
 * it. Moved back to the flat it keeps its height over the ground, moved into the water its height over the surface
 * it floats on. A dragged destructable is on the ground under it while it moves. Ctrl+Page Up leaves a unit as it
 * is; a moved unit stands on the ground. The saved map holds the raised doodad. */
static void TH_Step(void) {
    dooDoodad_t const *d = ed.doc.open ? TH_Doodad(TH_FLOAT) : NULL;
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        th.was = *d;
        T_ASSERT(d->pos[2] == 0 && d->flags == W3_PLACE_FLAGS);
        T_EQ(W3_GroundZ(ed.doc.w3e, NULL, th_slope), TH_SLOPE);
        TH_Move(LAYER_DOODADS, TH_FLOAT, th_slope);
        T_ASSERT(d->pos[0] == th_slope[0] && d->pos[1] == th_slope[1]);
        T_EQ(d->pos[2], TH_SLOPE); /* on the ground where it stands now; it kept z 0 before */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 1:
        T_ASSERT(!memcmp(d->pos, th.was.pos, sizeof(d->pos)));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 2:
        T_EQ(d->pos[2], TH_SLOPE);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == TH_FLOAT && ed.doc.count == 1);
        TH_Page(SDLK_PAGEUP, 0), te.stage++;
        break;
    case 3:
        T_EQ(ed.doc.count, 2u);
        T_EQ(d->pos[2], TH_SLOPE + TH_STEP);
        T_EQ(d->flags, W3_PLACE_FLAGS | W3_PLACE_FIXED_Z); /* the flag the 1.29.2 maps' raised doodads carry */
        TH_Page(SDLK_PAGEUP, 3), te.stage++;
        break;
    case 4: /* a second press is a second edit; the three repeats of the held key belong to it */
        T_EQ(ed.doc.count, 3u);
        T_EQ(d->pos[2], TH_SLOPE + 5 * TH_STEP);
        TH_Page(SDLK_PAGEDOWN, 0), te.stage++;
        break;
    case 5:
        T_EQ(ed.doc.count, 4u);
        T_EQ(d->pos[2], TH_SLOPE + 4 * TH_STEP);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 6:
        T_EQ(d->pos[2], TH_SLOPE + 5 * TH_STEP); /* Undo takes back the lowering, then the held key's four steps */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 7:
        T_EQ(d->pos[2], TH_SLOPE + TH_STEP);
        TE_Key(SDLK_y, KMOD_LCTRL), TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 8:
        if (ed.doc.done != 4) break;
        TH_Move(LAYER_DOODADS, TH_FLOAT, th_flat);
        T_EQ(d->pos[2], 4 * TH_STEP); /* its height over the ground went with it */
        T_ASSERT(d->flags & W3_PLACE_FIXED_Z);
        TH_Move(LAYER_DOODADS, TH_FLOAT, th_water);
        T_EQ(d->pos[2], th_editions[th.edition].water + 4 * TH_STEP); /* it floats: over the surface */
        if (!Ed_Project(TH_Doodad(TH_CRATE)->pos[0], TH_Doodad(TH_CRATE)->pos[1], 0, &p)) break;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 9:
        T_EQ(ed.drag, DRAG_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == TH_CRATE);
        if (!Ed_Project(th_slope[0], th_slope[1], TH_SLOPE, &p)) break;
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 10: { /* while it is dragged it is on the ground under it, not at the z it was picked up at */
        dooDoodad_t const *c = TH_Doodad(TH_CRATE);
        T_ASSERT(c->pos[2] > 0 && c->pos[2] == W3_GroundZ(ed.doc.w3e, NULL, c->pos));
        TE_Up(), te.stage++;
        break;
    }
    case 11:
        T_EQ(ed.doc.count, 7u);
        T_ASSERT(TH_Doodad(TH_CRATE)->pos[2] == W3_GroundZ(ed.doc.w3e, NULL, TH_Doodad(TH_CRATE)->pos));
        T_EQ(TH_Doodad(TH_CRATE)->flags, W3_PLACE_FLAGS);
        ed.sel = (edPick_t){ LAYER_UNITS, TH_UNIT };
        memcpy(th.unit, Ed_Pos(LAYER_UNITS, TH_UNIT), sizeof(th.unit));
        TH_Page(SDLK_PAGEUP, 0), te.stage++;
        break;
    case 12:
        T_EQ(ed.doc.count, 7u); /* a unit stands on the ground in the game whatever its z: the keys leave it */
        T_ASSERT(!memcmp(th.unit, Ed_Pos(LAYER_UNITS, TH_UNIT), sizeof(th.unit)));
        TH_Move(LAYER_UNITS, TH_UNIT, th_slope);
        T_EQ(Ed_Pos(LAYER_UNITS, TH_UNIT)[2], TH_SLOPE);
        ed.sel = (edPick_t){ LAYER_DOODADS, -1 };
        TH_Page(SDLK_PAGEUP, 0), te.stage++;
        break;
    case 13:
        T_EQ(ed.doc.count, 8u); /* nothing selected: nothing raised */
        TE_RemoveSaved(th_editions[th.edition].saved);
        T_ASSERT(Ed_SaveAs(th_editions[th.edition].saved));
        TH_CheckSaved();
        te.stage++;
        break;
    case 14: te.stage++; break;
    case 15: TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break; /* saved: it quits without a question */
    }
}

TEST(editor, a_doodad_keeps_its_height_and_ctrl_page_keys_change_it) {
    FOR_LOOP(e, sizeof(th_editions) / sizeof(*th_editions)) {
        th.edition = e;
        TE_Begin(TH_Step);
        Cvar_Set("fs_expansion", th_editions[e].expansion);
        TE_Run(th_editions[e].map);
        T_EQ(te.stage, (uint32_t)TH_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
