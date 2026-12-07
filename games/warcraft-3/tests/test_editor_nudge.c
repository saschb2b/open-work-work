/*
 * test_editor_nudge.c - World Editor's Edit > Nudge Selection (docs/editor/nudge.md, games/warcraft-3/editor/
 * ed_nudge.c): the number pad moves, turns and scales the selected doodad or unit a step, the Edit menu's rows do the
 * same, each step one edit that Undo takes back; an object with a pathing texture steps its grid and its pathing
 * follows; a step off the map does nothing. On the pathing maps of both editions (tools/wc3fixturegen.py): doodad 0
 * XTst a 4 by 4 wall on the grid, doodad 4 XNon without a pathing texture, unit 1 a footman.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_placing.h"

#define TN_WALL 0     // war3map.doo index of XTst, the wall with a pathing texture
#define TN_FREE 4     // war3map.doo index of XNon, the doodad without one
#define TN_UNIT 1     // war3mapUnits.doo index of the footman
#define TN_MOVE 16.0f // world units; ed_nudge.c's step for an object on no grid
#define TN_TURN 15.0f // degrees; its turn
#define TN_NEAR 1e-4f // radians and scale; how far a float sum may lie from the step's
#define TN_EDGE 12    // steps of TN_MOVE from XNon's x (-320) to the map's west edge (-512)
#define TN_STAGES 21  // the stage the step leaves

static struct {
    cstring_t expansion, map, saved;
    char letter;
} const tn_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Nudge.w3m", 'R' },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Nudge.w3x", 'X' },
};

static struct {
    uint32_t edition, left;  /* left: steps taken towards the west edge */
    dooDoodad_t free, wall;  /* the doodads as the map opened them */
    dooUnit_t unit;
} tn;

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TN_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tn_editions[tn.edition].letter;
    return s;
}

static dooDoodad_t const *TN_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static dooUnit_t const *TN_Unit(void) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[TN_UNIT]; }
static bool TN_Near(float a, float b) { return fabsf(a - b) <= TN_NEAR; }
static void TN_Select(edLayer_t layer, int32_t index) { ed.sel = (edPick_t){ layer, index }; }

/* The saved map holds the nudged doodads and the unit where the document has them. */
static void TN_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tn_editions[tn.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *uf = W3Map_Find(&doc, "war3mapUnits.doo"), *df = W3Map_Find(&doc, "war3map.doo");
    unitsFile_t const *units = uf ? uf->data : NULL;
    dooFile_t const *doo = df ? df->data : NULL;
    T_ASSERT(doo && ARRAY_COUNT(doo->doodads) > TN_FREE && units && ARRAY_COUNT(units->units) > TN_UNIT);
    if (doo && ARRAY_COUNT(doo->doodads) > TN_FREE && units && ARRAY_COUNT(units->units) > TN_UNIT) {
        dooDoodad_t const *f = &doo->doodads[TN_FREE], *w = &doo->doodads[TN_WALL];
        T_ASSERT(!memcmp(f->pos, TN_Doodad(TN_FREE)->pos, sizeof(f->pos)) && f->angle == TN_Doodad(TN_FREE)->angle);
        T_ASSERT(!memcmp(f->scale, TN_Doodad(TN_FREE)->scale, sizeof(f->scale)));
        T_ASSERT(!memcmp(w->pos, TN_Doodad(TN_WALL)->pos, sizeof(w->pos)));
        T_ASSERT(!memcmp(units->units[TN_UNIT].pos, TN_Unit()->pos, sizeof(tn.unit.pos)));
    }
    W3Map_Free(&doc);
    free(saved);
}

/* XNon selected: the pad's 4 moves it a step west, 9 a step north-east, each a move Undo names; / turns it 15 degrees
 * counter-clockwise, + scales every axis by 0.1; the Edit menu lists the heading, the rows and their keys' names, and
 * its Z row scales z alone; - three times brings x and y to 0.8. The wall steps its 64-unit grid and its 16 cells are
 * rebuilt where it stood and stands; a quarter turn of / keeps it on the grid. The footman steps north. XNon walks
 * west to the map's edge and no farther. With nothing selected a key does nothing and the rows are grey. Undo takes
 * the last step back. The saved map holds it all. */
static void TN_Step(void) {
    dooDoodad_t const *f = ed.doc.open ? TN_Doodad(TN_FREE) : NULL, *w = f ? TN_Doodad(TN_WALL) : NULL;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        tn.free = *f, tn.wall = *w, tn.unit = *TN_Unit(), tn.left = 0;
        TN_Select(LAYER_DOODADS, TN_FREE);
        TE_Key(SDLK_KP_4, 0), te.stage++;
        break;
    case 1:
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(f->pos[0] == tn.free.pos[0] - TN_MOVE && f->pos[1] == tn.free.pos[1]);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == TN_FREE); /* still selected: the next key goes on */
        TE_Key(SDLK_KP_9, 0), te.stage++;
        break;
    case 2:
        T_EQ(ed.doc.count, 2u);
        T_ASSERT(f->pos[0] == tn.free.pos[0] && f->pos[1] == tn.free.pos[1] + TN_MOVE);
        TE_Key(SDLK_KP_DIVIDE, 0), te.stage++;
        break;
    case 3:
        T_EQ(ed.doc.count, 3u);
        T_ASSERT(TN_Near(f->angle, tn.free.angle + (float)DEG2RAD(TN_TURN)));
        T_ASSERT(f->pos[0] == tn.free.pos[0]); /* no pathing texture: a turn moves nothing */
        TE_Key(SDLK_KP_PLUS, 0), te.stage++;
        break;
    case 4:
        T_EQ(ed.doc.count, 4u);
        FOR_LOOP(a, 3) T_ASSERT(TN_Near(f->scale[a], tn.free.scale[a] + 0.1f));
        if (TE_Click(TN_S("Bearbeiten-?"))) te.stage++;
        break;
    case 5:
        if (!TE_Find(TN_S("Stoßrichtung-Wahl-?"))) break;
        T_ASSERT(TE_Grey(TN_S("Stoßrichtung-Wahl-?")));     /* the heading, where World Editor has a submenu */
        T_ASSERT(TE_Find(TN_S("Nach links-?")) && !TE_Grey(TN_S("Nach links-?"))); /* the mnemonic's & taken out */
        T_ASSERT(TE_Find(TN_S("Ziffernblock-? 4")) && TE_Find(TN_S("Ziffernblock-? /")));
        T_ASSERT(TE_Find(TN_S("Nach rechts unten-?")) && TE_Find(TN_S("XY herunterskalieren-?")));
        /* Reign of Chaos's fixture strings lack the * key's name: the row shows the key, as any missing string */
        T_ASSERT((TE_Find("WESTRING_HOTKEY_NUMPAD_MULTIPLY") != NULL) == (tn_editions[tn.edition].letter == 'R'));
        T_ASSERT((TE_Find("Ziffernblock-X *") != NULL) == (tn_editions[tn.edition].letter == 'X'));
        if (TE_Click(TN_S("Z hochskalieren-?"))) te.stage++;
        break;
    case 6:
        if (ed.doc.count != 5) break;
        T_ASSERT(TN_Near(f->scale[2], tn.free.scale[2] + 0.2f) && TN_Near(f->scale[0], tn.free.scale[0] + 0.1f));
        TE_Key(SDLK_KP_MINUS, 0), te.stage++;
        break;
    case 7: case 8: TE_Key(SDLK_KP_MINUS, 0), te.stage++; break;
    case 9:
        T_EQ(ed.doc.count, 8u);
        T_ASSERT(TN_Near(f->scale[0], tn.free.scale[0] - 0.2f) && TN_Near(f->scale[2], tn.free.scale[2] - 0.1f));
        TN_Select(LAYER_DOODADS, TN_WALL);
        TE_Key(SDLK_KP_6, 0), te.stage++;
        break;
    case 10: /* the wall's 4 by 4 texture: a step is its grid's 64, and 16 cells where it stood and 16 where it is */
        T_EQ(ed.doc.count, 9u);
        T_ASSERT(w->pos[0] == tn.wall.pos[0] + W3_PLACE_GRID && w->pos[1] == tn.wall.pos[1]);
        T_EQ(TE_Rebuilt((uint32_t[]){ 14, 12, 19, 15 }), 24u);
        FOR_LOOP(i, 6) TE_Key(SDLK_KP_DIVIDE, 0);
        te.stage++;
        break;
    case 11:
        if (ed.doc.count != 15) break;
        T_ASSERT(TN_Near(cosf(w->angle - tn.wall.angle - (float)M_PI / 2), 1));
        T_EQ(W3_FootTurns(w->angle), (W3_FootTurns(tn.wall.angle) + 1) & 3);
        T_ASSERT(W3_OnGrid(ed.doc.w3e, W3_PathTexture(Ed_PathTables(), w->id), w->angle, w->pos));
        TN_Select(LAYER_UNITS, TN_UNIT);
        TE_Key(SDLK_KP_8, 0), te.stage++;
        break;
    case 12:
        T_EQ(ed.doc.count, 16u);
        T_ASSERT(TN_Unit()->pos[0] == tn.unit.pos[0] && TN_Unit()->pos[1] == tn.unit.pos[1] + TN_MOVE);
        TN_Select(LAYER_DOODADS, TN_FREE);
        te.stage++;
        break;
    case 13: /* west to the edge, a step a frame pair; the step past it is refused */
        if (tn.left++ <= TN_EDGE) {
            TE_Key(SDLK_KP_4, 0);
            break;
        }
        T_EQ(f->pos[0], -512.0f);
        T_EQ(ed.doc.count, 16u + TN_EDGE);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 14:
        T_EQ(ed.sel.index, -1);
        TE_Key(SDLK_KP_6, 0), te.stage++;
        break;
    case 15:
        T_EQ(ed.doc.count, 16u + TN_EDGE); /* nothing selected: nothing nudged */
        if (TE_Click(TN_S("Bearbeiten-?"))) te.stage++;
        break;
    case 16:
        if (!TE_Find(TN_S("Nach links-?"))) break;
        T_ASSERT(TE_Grey(TN_S("Nach links-?")) && TE_Grey(TN_S("Z herunterskalieren-?")));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 17:
        if (TE_Find(TN_S("Nach links-?"))) break;
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 18:
        T_EQ(f->pos[0], -512.0f + TN_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == TN_FREE && ed.doc.done == 15u + TN_EDGE);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 19:
        T_EQ(f->pos[0], -512.0f);
        TE_RemoveSaved(tn_editions[tn.edition].saved);
        T_ASSERT(Ed_SaveAs(tn_editions[tn.edition].saved));
        TN_CheckSaved();
        te.stage++;
        break;
    case 20: TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break; /* saved: it quits without a question */
    }
}

TEST(editor, the_number_pad_nudges_the_selection) {
    FOR_LOOP(e, sizeof(tn_editions) / sizeof(*tn_editions)) {
        tn.edition = e;
        TE_Begin(TN_Step);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        TE_Run(tn_editions[e].map);
        T_EQ(te.stage, (uint32_t)TN_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
