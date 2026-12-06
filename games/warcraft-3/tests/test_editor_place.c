/*
 * test_editor_place.c - where a placement lands (docs/editor/exact-placement.md): World Editor 1.29.2 puts a unit, a
 * hero or an item under the pointer on no grid and a building on its pathing texture's grid, and so does a click here;
 * a script's ed_place x y (games/warcraft-3/editor/ed_control.c) places the chosen object at exactly that world point,
 * which no pixel reaches. Driven by command files through com_cmdfile as test_editor_control.c's, on the pathing maps
 * with test_editor_units.c's and test_editor_doodads.c's fixture tables: hXft a unit, hXbl a building on XOdd.tga's 2
 * by 6 cells, iXpm an item, XNon a doodad without a pathing texture.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TP_SCRIPT 1024 // bytes; one stage's script, its lines and the te_done line after them
#define TP_PLACED 4    // units the stages place: by a click, then a unit, a building and an item by ed_place
#define TP_NEAR 16.0f  // world units; how far the ground under a pixel may lie from the point ed_point asked for
#define TP_STAGES 10   // the stage the last script leaves

/* An edition's pathing map, the letter its fixture strings end in and where Save As puts it. */
static struct {
    cstring_t expansion, map, saved;
    char letter;
} const tp_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Place.w3m", 'R' },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Place.w3x", 'X' },
};

/* The world points the scripts name: where the pointer goes for the click, then ed_place's unit, building, item and
 * doodad. None is on a grid; the building's is the one test_editor_units.c's mouse test puts at -224 -288. */
static float const tp_click[2] = { 37, -91 }, tp_unit[2] = { 100.5f, -37.25f }, tp_bldg[2] = { -250, -300 };
static float const tp_item[2] = { 33.125f, 77.75f }, tp_dood[2] = { -100.25f, 50.5f }, tp_grid[2] = { -224, -288 };

static struct {
    uint32_t edition, units, doodads; /* the map's counts before placing */
    dooUnit_t placed[TP_PLACED];
    dooDoodad_t doodad;
    PATHSTR cmdfile;
} tp;

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TP_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tp_editions[tp.edition].letter;
    return s;
}

/* A command file into place as Com_RunCommandFile asks: written under another name and renamed. */
static void TP_CommandFile(cstring_t text) {
    PATHSTR tmp;
    T_ASSERT(snprintf(tmp, sizeof(tmp), "%s.tmp", tp.cmdfile) < (int)sizeof(tmp));
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(text, 1, strlen(text), f), strlen(text));
    fclose(f);
    T_EQ(rename(tmp, tp.cmdfile), 0);
}

/* The next stage's script: its lines, then te_done set to the stage it finishes. */
static void TP_Script(cstring_t fmt, ...) {
    char text[TP_SCRIPT];
    va_list args;
    va_start(args, fmt);
    int const n = vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    T_ASSERT(n > 0 && n < (int)sizeof(text) - 32);
    snprintf(text + n, sizeof(text) - (size_t)n, "\nset te_done %u\n", ++te.stage);
    TP_CommandFile(text);
}

static uint32_t TP_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }
static uint32_t TP_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
static dooUnit_t const *TP_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[tp.units + i]; }
static dooDoodad_t const *TP_Doodad(void) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[tp.doodads]; }

/* The last placed unit: one more than before, of id, at exactly x y on the ground; kept for the saved file. */
static void TP_Placed(uint32_t i, cstring_t id, float const at[2]) {
    T_EQ(TP_Units(), tp.units + i + 1);
    if (TP_Units() != tp.units + i + 1) return;
    dooUnit_t const *u = TP_Unit(i);
    T_EQ(u->id, FS_SLKKey(id));
    T_ASSERT(u->pos[0] == at[0] && u->pos[1] == at[1]);
    T_ASSERT(u->pos[2] == W3_GroundZ(ed.doc.w3e, NULL, u->pos));
    T_EQ(ed.doc.count, i + 1);
    tp.placed[i] = *u;
}

/* The Unit palette's object of an id chosen, as a click on its icon does. */
static void TP_Choose(cstring_t id) {
    edu.object = -1;
    FOR_LOOP(i, ARRAY_COUNT(edu.objects)) if (edu.objects[i].b.value == FS_SLKKey(id)) edu.object = (int32_t)i;
    T_ASSERT(edu.object >= 0);
}

/* The saved map's war3mapUnits.doo and war3map.doo hold the placements at the positions the document had. */
static void TP_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tp_editions[tp.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *uf = W3Map_Find(&doc, "war3mapUnits.doo"), *df = W3Map_Find(&doc, "war3map.doo");
    unitsFile_t const *units = uf ? uf->data : NULL;
    dooFile_t const *doo = df ? df->data : NULL;
    T_ASSERT(units && ARRAY_COUNT(units->units) == tp.units + TP_PLACED);
    FOR_LOOP(i, units && ARRAY_COUNT(units->units) == tp.units + TP_PLACED ? TP_PLACED : 0) {
        dooUnit_t const *u = &units->units[tp.units + i];
        T_ASSERT(u->id == tp.placed[i].id && !memcmp(u->pos, tp.placed[i].pos, sizeof(u->pos)));
    }
    T_ASSERT(units && units->units[tp.units + 1].pos[0] == tp_unit[0] && units->units[tp.units + 1].pos[1] == tp_unit[1]);
    T_ASSERT(doo && ARRAY_COUNT(doo->doodads) == tp.doodads + 1);
    if (doo && ARRAY_COUNT(doo->doodads) == tp.doodads + 1)
        T_ASSERT(!memcmp(doo->doodads[tp.doodads].pos, tp.doodad.pos, sizeof(tp.doodad.pos)));
    W3Map_Free(&doc);
    free(saved);
}

/* Each edition, by command files alone. ed_place with nothing chosen, off the map and without numbers places nothing
 * (each logged). U shows the Unit palette; the unit's icon clicked, the pointer over a world point, a click: the unit
 * stands on the ground the editor picks under that pixel, on no grid, as World Editor's. ed_place then puts a unit at
 * exactly its numbers, a building on its pathing texture's grid, an item and a doodad at exactly theirs; Ctrl+Z five
 * times empties the map again, Ctrl+Y five times brings all back where they were; Save As writes them. */
static void TP_Step(void) {
    char state[1024];
    float x, y;
    vec3_t hit;
    if (Cvar_Integer("te_done", 0) != (int)te.stage) return; /* the last stage's script is still running */
    if (ed.doc.open) Ed_StateLine(state, sizeof(state));
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        tp.units = TP_Units(), tp.doodads = TP_Doodads();
        TP_Script("ed_place 10 20\ned_place 99999 0\ned_place 1\ned_place 1 x\ned_key u");
        break;
    case 1:
        if (!TE_Icon(TP_S("BTNTesthXft-?.blp"), &x, &y)) break;
        T_ASSERT(TP_Units() == tp.units && ed.doc.count == 0 && edd.palette == PALETTE_UNITS);
        TP_Script("ed_click %d %d\ned_camera 0 0\ned_point %g %g\ned_click", (int)x, (int)y, tp_click[0], tp_click[1]);
        break;
    case 2: {
        struct nk_vec2 const at = ed.nk->input.mouse.pos;
        T_ASSERT(ed.re->TraceLocation(&ed.view, at.x, at.y, &hit));
        TP_Placed(0, "hXft", (float[]){ hit.x, hit.y });
        T_ASSERT(fabsf(hit.x - tp_click[0]) <= TP_NEAR && fabsf(hit.y - tp_click[1]) <= TP_NEAR);
        TP_Script("ed_place %g %g\ned_state", tp_unit[0], tp_unit[1]);
        break;
    }
    case 3:
        if (!TE_Icon(TP_S("BTNTesthXbl-?.blp"), &x, &y)) break;
        TP_Placed(1, "hXft", tp_unit);
        T_ASSERT(strstr(state, " object=hXft owner=0 ") && strstr(state, " history=2/2 "));
        TP_Script("ed_click %d %d\ned_place %g %g", (int)x, (int)y, tp_bldg[0], tp_bldg[1]);
        break;
    case 4:
        TP_Placed(2, "hXbl", tp_grid);
        TP_Choose("iXpm");
        TP_Script("ed_place %g %g", tp_item[0], tp_item[1]);
        break;
    case 5:
        TP_Placed(3, "iXpm", tp_item);
        edd.palette = PALETTE_DOODADS, edu.object = edd.object = -1; /* the Layer menu's Doodads, then XNon's row */
        FOR_LOOP(i, ARRAY_COUNT(edd.objects)) if (edd.objects[i].row->id == FS_SLKKey("XNon")) edd.object = (int32_t)i;
        T_ASSERT(edd.object >= 0);
        TP_Script("ed_place %g %g", tp_dood[0], tp_dood[1]);
        break;
    case 6:
        T_EQ(TP_Doodads(), tp.doodads + 1);
        if (TP_Doodads() != tp.doodads + 1) break;
        tp.doodad = *TP_Doodad();
        T_ASSERT(tp.doodad.id == FS_SLKKey("XNon") && tp.doodad.pos[0] == tp_dood[0] && tp.doodad.pos[1] == tp_dood[1]);
        T_ASSERT(TP_Units() == tp.units + TP_PLACED && ed.doc.count == TP_PLACED + 1);
        TP_Script("ed_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z");
        break;
    case 7:
        T_ASSERT(TP_Units() == tp.units && TP_Doodads() == tp.doodads && ed.doc.done == 0);
        T_ASSERT(strstr(state, " changed=0 ") != NULL);
        TP_Script("ed_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y");
        break;
    case 8:
        T_ASSERT(TP_Units() == tp.units + TP_PLACED && TP_Doodads() == tp.doodads + 1 && ed.doc.done == TP_PLACED + 1);
        FOR_LOOP(i, TP_Units() == tp.units + TP_PLACED ? TP_PLACED : 0)
            T_ASSERT(!memcmp(TP_Unit(i)->pos, tp.placed[i].pos, sizeof(tp.placed[i].pos)));
        TE_RemoveSaved(tp_editions[tp.edition].saved);
        TP_Script("ed_key ctrl+s\ned_key ctrl+a\ned_type %s\ned_key Return", tp_editions[tp.edition].saved);
        break;
    case 9:
        T_STREQ(ed.doc.path, tp_editions[tp.edition].saved);
        TP_CheckSaved();
        TP_CommandFile("ed_keydown ctrl+q\n"), te.stage++; /* quits: no te_done comes after */
        break;
    }
}

TEST(editor, a_click_places_under_the_pointer_and_ed_place_at_exact_coordinates) {
    snprintf(tp.cmdfile, sizeof(tp.cmdfile), "%s", Test_TempPath("editor-place.cmd"));
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        tp.edition = e;
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        Cvar_Set("te_done", "0");
        Cvar_Set("com_cmdfile", tp.cmdfile);
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, (uint32_t)TP_STAGES);
        SDL_SetModState(KMOD_NONE); /* the last Ctrl went down and never up: the editor had quit */
    }
    Cvar_Set("com_cmdfile", "");
    Cvar_Set("fs_expansion", "0");
}
