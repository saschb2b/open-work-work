/*
 * test_editor_clip.c - cut, copy and paste of placed objects (docs/editor/clipboard.md,
 * games/warcraft-3/editor/ed_clip.c): Copy keeps the selected doodads and units, Paste makes the pointer carry them
 * and a click puts them down around it as one edit with creation numbers of their own, again at every further click
 * until Escape; Cut copies and deletes; the Edit menu's items, their toolbar buttons and the edit's name are the
 * edition's strings and icons. By mouse and keys through the host's real loop, on the pathing maps of both editions,
 * and the saved map read back through the game's own readers.
 */
#include <math.h>
#include <stdlib.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"

#define TC_STAGES 27  // the stage the last step leaves
#define TC_DOODADS 5  // the pathing maps' doodads
#define TC_UNITS 6    // and units
#define TC_GHOST 12.0f // pixels; the side of the outline a pasted object's place is shown by (ed_doodad.c's ED_PREVIEW twice)

static struct {
    char tag;            /* the edition's letter in its fixture strings */
    cstring_t saved;     /* where the pasted map is saved */
    dooDoodad_t doodad;  /* doodad 2 as the map opened */
    dooUnit_t unit;      /* unit 0, and from the cut on unit 1 */
    uint32_t top[2];     /* the highest creation number of the map's doodads and units */
} tc;

static dooDoodad_t const *TC_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static dooUnit_t const *TC_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }
static uint32_t TC_Records(edLayer_t layer) { return ARRAY_COUNT(Ed_List(layer)->recs); }

/* A number of ed_state's line: selection=, clipboard=, paste=. */
static uint32_t TC_State(cstring_t key) {
    char state[2304];
    Ed_StateLine(state, sizeof(state));
    cstring_t const at = strstr(state, key);
    T_NOT_NULL(at);
    return at ? (uint32_t)atoi(at + strlen(key)) : 0;
}

static struct nk_vec2 TC_At(float x, float y, float z) {
    struct nk_vec2 p = { 0, 0 };
    T_ASSERT(Ed_Project(x, y, z, &p));
    return p;
}

static void TC_Click(struct nk_vec2 p) { TE_Down(p.x, p.y), te.release = true; }

/* Whether the frame drew a placing outline centred on a window point, within the two roundings between a pointer and
 * an outline: the stand-in's trace of the pointer to the ground and Nuklear's shorts. */
static bool TC_Ghost(struct nk_vec2 p) {
    FOR_LOOP(i, te.num_outlines) {
        struct nk_rect const r = te.outlines[i];
        if (r.w == TC_GHOST && fabsf(r.x + r.w / 2 - p.x) <= 2 * TE_SLOP && fabsf(r.y + r.h / 2 - p.y) <= 2 * TE_SLOP) return true;
    }
    return false;
}

/* Every creation number of a layer is its record's alone. */
static bool TC_Numbered(edLayer_t layer) {
    FOR_LOOP(i, TC_Records(layer)) FOR_LOOP(k, i) {
        if (layer == LAYER_DOODADS ? TC_Doodad(i)->editorId == TC_Doodad(k)->editorId : TC_Unit(i)->editorId == TC_Unit(k)->editorId) return false;
    }
    return true;
}

/* The doodad and the unit a paste put at the lists' ends: the copied records but for where they stand and their
 * numbers, as far apart as the copied two, the unit (the selection's main object) under the pointer. */
static void TC_CheckPasted(uint32_t pastes) {
    dooDoodad_t const *d = TC_Doodad(TC_Records(LAYER_DOODADS) - 1);
    dooUnit_t const *u = TC_Unit(TC_Records(LAYER_UNITS) - 1);
    struct nk_vec2 const p = TC_At(u->pos[0], u->pos[1], u->pos[2]);
    T_EQ(TC_Records(LAYER_DOODADS), TC_DOODADS + pastes);
    T_EQ(TC_Records(LAYER_UNITS), TC_UNITS + pastes);
    T_ASSERT(d->id == tc.doodad.id && d->variation == tc.doodad.variation && d->angle == tc.doodad.angle && d->life == tc.doodad.life);
    T_ASSERT(!memcmp(d->scale, tc.doodad.scale, sizeof(d->scale)));
    T_ASSERT(u->id == tc.unit.id && u->player == tc.unit.player && u->angle == tc.unit.angle && u->life == tc.unit.life);
    T_FEQ(d->pos[0] - u->pos[0], tc.doodad.pos[0] - tc.unit.pos[0], 0.01f);
    T_FEQ(d->pos[1] - u->pos[1], tc.doodad.pos[1] - tc.unit.pos[1], 0.01f);
    T_ASSERT(fabsf(p.x - te.mx) <= 2 * TE_SLOP && fabsf(p.y - te.my) <= 2 * TE_SLOP);
    T_EQ(d->editorId, tc.top[0] + pastes);
    T_EQ(u->editorId, tc.top[1] + pastes);
    T_ASSERT(TC_Numbered(LAYER_DOODADS) && TC_Numbered(LAYER_UNITS));
    T_EQ(TC_State(" selection="), 2u); /* what was pasted is the selection */
    T_ASSERT(TE_Selected(LAYER_DOODADS, TC_Records(LAYER_DOODADS) - 1) && TE_Selected(LAYER_UNITS, TC_Records(LAYER_UNITS) - 1));
}

/* The saved map through the game's readers: both lists as the document has them. */
static void TC_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tc.saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo"), *units = W3Map_Find(&doc, "war3mapUnits.doo");
    T_ASSERT(doo && doo->data && units && units->data);
    if (doo && doo->data && units && units->data) {
        dooFile_t const *d = doo->data;
        unitsFile_t const *u = units->data;
        T_EQ(ARRAY_COUNT(d->doodads), TC_Records(LAYER_DOODADS));
        T_EQ(ARRAY_COUNT(u->units), TC_Records(LAYER_UNITS));
        FOR_LOOP(i, MIN(ARRAY_COUNT(d->doodads), TC_Records(LAYER_DOODADS))) {
            T_ASSERT(d->doodads[i].id == TC_Doodad(i)->id && d->doodads[i].editorId == TC_Doodad(i)->editorId);
            T_ASSERT(!memcmp(d->doodads[i].pos, TC_Doodad(i)->pos, sizeof(d->doodads[i].pos)));
        }
        FOR_LOOP(i, MIN(ARRAY_COUNT(u->units), TC_Records(LAYER_UNITS))) {
            T_ASSERT(u->units[i].id == TC_Unit(i)->id && u->units[i].editorId == TC_Unit(i)->editorId);
            T_ASSERT(!memcmp(u->units[i].pos, TC_Unit(i)->pos, sizeof(u->units[i].pos)));
        }
    }
    W3Map_Free(&doc);
    free(saved);
}

static void TC_StepCut(void);

/* Stages 0 to 13: copy, paste twice, undo and redo. */
static void TC_Step(void) {
    char label[96];
    float x, y;
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0: /* nothing selected, nothing copied: the three buttons are faded */
        if (TE_Icon("Editor-Toolbar-OpenMap.blp", &x, &y) != 255) break;
        T_EQ(TC_Records(LAYER_DOODADS), (uint32_t)TC_DOODADS);
        T_EQ(TC_Records(LAYER_UNITS), (uint32_t)TC_UNITS);
        tc.doodad = *TC_Doodad(2), tc.unit = *TC_Unit(0);
        FOR_LOOP(i, TC_DOODADS) tc.top[0] = MAX(tc.top[0], TC_Doodad(i)->editorId);
        FOR_LOOP(i, TC_UNITS) tc.top[1] = MAX(tc.top[1], TC_Unit(i)->editorId);
        T_EQ(TE_Icon("Editor-Toolbar-Cut.blp", &x, &y), ED_TOOL_FADE);
        T_EQ(TE_Icon(TE_Tagged("Editor-Toolbar-Copy-#.blp", tc.tag, label, sizeof(label)), &x, &y), ED_TOOL_FADE);
        T_EQ(TE_Icon("Editor-Toolbar-Paste.blp", &x, &y), ED_TOOL_FADE);
        TE_Key(SDLK_v, KMOD_LCTRL), te.stage++; /* nothing to paste: no mode */
        break;
    case 1:
        T_EQ(TC_State(" paste="), 0u);
        TC_Click(TC_At(tc.doodad.pos[0], tc.doodad.pos[1], tc.doodad.pos[2])), te.stage++;
        break;
    case 2:
        SDL_SetModState(KMOD_LSHIFT);
        TC_Click(TC_At(tc.unit.pos[0], tc.unit.pos[1], tc.unit.pos[2])), te.stage++;
        break;
    case 3: /* a doodad and a unit selected: Cut and Copy can run, Paste not yet */
        SDL_SetModState(KMOD_NONE);
        T_EQ(TC_State(" selection="), 2u);
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == 0);
        T_EQ(TE_Icon("Editor-Toolbar-Cut.blp", &x, &y), 255);
        T_EQ(TE_Icon(TE_Tagged("Editor-Toolbar-Copy-#.blp", tc.tag, label, sizeof(label)), &x, &y), 255);
        T_EQ(TE_Icon("Editor-Toolbar-Paste.blp", &x, &y), ED_TOOL_FADE);
        T_EQ(TC_State(" clipboard="), 0u);
        TE_Key(SDLK_c, KMOD_LCTRL), te.stage++;
        break;
    case 4: /* copied: no edit, the selection stays, Paste can run */
        T_EQ(TC_State(" clipboard="), 2u);
        T_EQ(TC_State(" selection="), 2u);
        T_EQ(ed.doc.count, 0u);
        T_EQ(TE_Icon("Editor-Toolbar-Paste.blp", &x, &y), 255);
        TE_Key(SDLK_v, KMOD_LCTRL), te.stage++;
        break;
    case 5: /* pasting: the status bar says so, and nothing is placed before a click */
        T_EQ(TC_State(" paste="), 1u);
        T_NOT_NULL(TE_Find(TE_Tagged("Objekte einfügen-#", tc.tag, label, sizeof(label))));
        T_EQ(ed.doc.count, 0u);
        TE_Move(TC_At(200, -250, 0).x, TC_At(200, -250, 0).y), te.stage++;
        break;
    case 6: { /* the pointer carries them: the main object's outline under it, the other's as far from it as copied */
        struct nk_vec2 const u = TC_At(tc.unit.pos[0], tc.unit.pos[1], tc.unit.pos[2]);
        struct nk_vec2 const d = TC_At(tc.doodad.pos[0], tc.doodad.pos[1], tc.doodad.pos[2]);
        T_ASSERT(TC_Ghost(nk_vec2(te.mx, te.my)));
        T_ASSERT(!TC_Ghost(u) && !TC_Ghost(d));
        T_EQ(TC_Records(LAYER_DOODADS) + TC_Records(LAYER_UNITS), (uint32_t)(TC_DOODADS + TC_UNITS));
        TC_Click(nk_vec2(te.mx, te.my)), te.stage++;
        break;
    }
    case 7: /* one edit put both down; it is named Paste in the Edit menu */
        TC_CheckPasted(1);
        T_ASSERT(ed.doc.count == 1 && ed.doc.done == 1);
        T_EQ(TC_State(" paste="), 1u); /* and the pointer still carries them */
        if (TE_Click(TE_Tagged("Bearbeiten-#", tc.tag, label, sizeof(label)))) te.stage++;
        break;
    case 8:
        if (TE_Click(TE_Tagged("Rückgängig-#: Doodads einfügen-#", tc.tag, label, sizeof(label)))) te.stage++;
        break;
    case 9: /* one Undo takes both out again */
        T_EQ(TC_Records(LAYER_DOODADS), (uint32_t)TC_DOODADS);
        T_EQ(TC_Records(LAYER_UNITS), (uint32_t)TC_UNITS);
        T_EQ(ed.doc.done, 0u);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 10:
        TE_Move(TC_At(200, -250, 0).x, TC_At(200, -250, 0).y), te.stage++;
        break;
    case 11:
        TC_CheckPasted(1);
        TE_Move(TC_At(-150, -420, 0).x, TC_At(-150, -420, 0).y), te.stage++;
        break;
    case 12: TC_Click(nk_vec2(te.mx, te.my)), te.stage++; break;
    case 13: /* a second click, a second copy, an edit of its own */
        TC_CheckPasted(2);
        T_ASSERT(ed.doc.count == 2 && ed.doc.done == 2);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    default: TC_StepCut(); break;
    }
}

/* Stages 14 on: Escape, Cut, the toolbar and the menu, the save. */
static void TC_StepCut(void) {
    char label[96];
    float x, y;
    switch (te.stage) {
    case 14: /* Escape ends the pasting: a click places nothing */
        T_EQ(TC_State(" paste="), 0u);
        T_ASSERT(!TE_Find(TE_Tagged("Objekte einfügen-#", tc.tag, label, sizeof(label))));
        T_ASSERT(!TC_Ghost(nk_vec2(te.mx, te.my)));
        TC_Click(TC_At(200, 400, 0)), te.stage++;
        break;
    case 15:
        T_EQ(TC_Records(LAYER_DOODADS) + TC_Records(LAYER_UNITS), (uint32_t)(TC_DOODADS + TC_UNITS + 4));
        T_EQ(ed.doc.count, 2u);
        tc.unit = *TC_Unit(1);
        TC_Click(TC_At(tc.unit.pos[0], tc.unit.pos[1], tc.unit.pos[2])), te.stage++;
        break;
    case 16:
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == 1);
        TE_Key(SDLK_x, KMOD_LCTRL), te.stage++;
        break;
    case 17: /* cut: gone from the map as one edit, and alone on the clipboard; the toolbar's Paste */
        T_EQ(TC_Records(LAYER_UNITS), (uint32_t)(TC_UNITS + 1));
        T_EQ(ed.doc.count, 3u);
        T_EQ(TC_State(" clipboard="), 1u);
        T_EQ(TC_State(" selection="), 0u);
        T_EQ(TE_Icon("Editor-Toolbar-Paste.blp", &x, &y), 255);
        TC_Click(nk_vec2(x, y)), te.stage++;
        break;
    case 18:
        T_EQ(TC_State(" paste="), 1u);
        T_NOT_NULL(TE_Find(TE_Tagged("Einfügen-#!", tc.tag, label, sizeof(label)))); /* the button's tooltip */
        TE_Move(TC_At(-420, 50, 0).x, TC_At(-420, 50, 0).y), te.stage++;
        break;
    case 19: TC_Click(nk_vec2(te.mx, te.my)), te.stage++; break;
    case 20: { /* the cut unit is back, where the pointer is, under a number of its own */
        dooUnit_t const *u = TC_Unit(TC_Records(LAYER_UNITS) - 1);
        T_EQ(TC_Records(LAYER_UNITS), (uint32_t)(TC_UNITS + 2));
        T_ASSERT(u->id == tc.unit.id && u->player == tc.unit.player && u->angle == tc.unit.angle);
        T_ASSERT(fabsf(u->pos[0] - tc.unit.pos[0]) > 1);
        T_ASSERT(TC_Numbered(LAYER_UNITS));
        T_EQ(ed.doc.count, 4u);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    }
    case 21: if (TE_Click(TE_Tagged("Bearbeiten-#", tc.tag, label, sizeof(label)))) te.stage++; break;
    case 22: /* the Edit menu: Cut and Copy greyed with nothing selected, Paste not; the last edit is a paste of units */
        if (!TE_Find(TE_Tagged("Einfügen-#", tc.tag, label, sizeof(label)))) break;
        T_ASSERT(TE_Grey(TE_Tagged("Ausschneiden-#", tc.tag, label, sizeof(label))));
        T_ASSERT(TE_Grey(TE_Tagged("Kopieren-#", tc.tag, label, sizeof(label))));
        T_ASSERT(!TE_Grey(TE_Tagged("Einfügen-#", tc.tag, label, sizeof(label))));
        T_NOT_NULL(TE_Find(TE_Tagged("Rückgängig-#: Einheiten einfügen-#", tc.tag, label, sizeof(label))));
        T_ASSERT(TE_Find(TE_Tagged("STRG-#+X", tc.tag, label, sizeof(label))) && TE_Find(TE_Tagged("STRG-#+C", tc.tag, label, sizeof(label))));
        T_NOT_NULL(TE_Find(TE_Tagged("STRG-#+V", tc.tag, label, sizeof(label))));
        if (TE_Click(TE_Tagged("Einfügen-#", tc.tag, label, sizeof(label)))) te.stage++;
        break;
    case 23:
        T_EQ(TC_State(" paste="), 1u);
        TE_Key(SDLK_d, 0), te.stage++; /* the Doodad palette: another tool ends the pasting when it takes an object */
        break;
    case 24:
        T_EQ(TC_State(" paste="), 1u);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 25:
        T_EQ(TC_State(" paste="), 0u);
        TE_RemoveSaved(tc.saved);
        T_ASSERT(Ed_SaveAs(tc.saved));
        TC_CheckSaved();
        te.stage++;
        break;
    case 26:
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_clip, copy_cut_and_paste_put_objects_down_at_the_pointer_as_one_edit) {
    static struct { cstring_t expansion, map, saved; char tag; } const editions[] = {
        { "0", TE_PATHING, "Maps\\Doc\\Pasted.w3m", 'R' },
        { "1", TE_PATHING_TFT, "Maps\\Doc\\Pasted.w3x", 'X' },
    };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        memset(&tc, 0, sizeof(tc));
        tc.tag = editions[e].tag, tc.saved = editions[e].saved;
        TE_Begin(TC_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        TE_Run(editions[e].map);
        T_EQ(te.stage, (uint32_t)TC_STAGES);
        SDL_SetModState(KMOD_NONE);
    }
    Cvar_Set("fs_expansion", "0");
}
