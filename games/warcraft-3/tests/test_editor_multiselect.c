/*
 * test_editor_multiselect.c - a selection of several objects (docs/editor/selection.md,
 * games/warcraft-3/editor/ed_select.c, ed_group.c): Shift adds a clicked object and takes it out again, a left drag
 * from bare ground draws a rectangle that selects what stands in it and leaves the camera where it is, a drag on one
 * of the set moves them all and Delete removes them all, each one edit that Undo takes back whole, and Select All from
 * the Edit menu and by Ctrl+A takes the palette's layer. By mouse and keys through the host's real loop, on the
 * pathing maps of both editions. What is selected is read from ed_state's selection= and from what the frame drew.
 */
#include <math.h>
#include <stdlib.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_doodad.h"

#define TM_STAGES 24  // the stage the last step leaves
#define TM_DOODADS 5  // the pathing maps' doodads
#define TM_UNITS 6    // and units, in a row from the north-west: 0 to 4 go into the rectangle, 5 stays out
#define TM_DRAG_X 40  // pixels; how far the set is dragged
#define TM_DRAG_Y 20  // pixels

static struct {
    char tag;                       /* the edition's letter in its fixture strings */
    float cam[2];                   /* the camera before the rectangle */
    struct nk_rect rect;            /* the rectangle dragged */
    uint32_t in;                    /* records whose position it holds */
    float doodads[TM_DOODADS][2], units[TM_UNITS][2]; /* x and y as the map opened */
    uint8_t *wpm;                   /* war3map.wpm's cells as the map opened */
    float moved[2];                 /* how far the dragged unit went, world units */
} tm;

/* ed_state's selection=: how many doodads and units are selected. */
static uint32_t TM_Count(void) {
    char state[2304];
    Ed_StateLine(state, sizeof(state));
    cstring_t const at = strstr(state, " selection=");
    return at ? (uint32_t)atoi(at + 11) : 0;
}

static struct nk_vec2 TM_At(edLayer_t layer, uint32_t index) {
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 p = { 0, 0 };
    T_ASSERT(Ed_Project(pos[0], pos[1], pos[2], &p));
    return p;
}

static bool TM_In(edLayer_t layer, uint32_t index) {
    struct nk_vec2 const p = TM_At(layer, index);
    return p.x >= tm.rect.x && p.y >= tm.rect.y && p.x <= tm.rect.x + tm.rect.w && p.y <= tm.rect.y + tm.rect.h;
}

static uint32_t TM_Records(edLayer_t layer) { return ARRAY_COUNT(Ed_List(layer)->recs); }

/* How many records of both layers the last frame showed selected. */
static uint32_t TM_Shown(void) {
    uint32_t n = 0;
    FOR_LOOP(i, TM_Records(LAYER_DOODADS)) n += TE_Selected(LAYER_DOODADS, i);
    FOR_LOOP(i, TM_Records(LAYER_UNITS)) n += TE_Selected(LAYER_UNITS, i);
    return n;
}

/* Every record where the map had it (but, with moved, the rectangle's by the drag) and the pathing as it was. */
static void TM_CheckPlaces(bool moved) {
    wpmFile_t const *wpm = ed.doc.wpm;
    T_EQ(TM_Records(LAYER_DOODADS), (uint32_t)TM_DOODADS);
    T_EQ(TM_Records(LAYER_UNITS), (uint32_t)TM_UNITS);
    if (TM_Records(LAYER_DOODADS) != TM_DOODADS || TM_Records(LAYER_UNITS) != TM_UNITS) return;
    FOR_LOOP(i, TM_DOODADS + TM_UNITS) {
        edLayer_t const layer = i < TM_DOODADS ? LAYER_DOODADS : LAYER_UNITS;
        uint32_t const index = i < TM_DOODADS ? i : i - TM_DOODADS;
        float const *was = i < TM_DOODADS ? tm.doodads[index] : tm.units[index], *pos = Ed_Pos(layer, index);
        bool const went = moved && TE_Selected(layer, index);
        T_FEQ(pos[0], was[0] + (went ? tm.moved[0] : 0), 0.01f);
        T_FEQ(pos[1], was[1] + (went ? tm.moved[1] : 0), 0.01f);
    }
    if (!moved) T_ASSERT(!memcmp(tm.wpm, wpm->cells, (size_t)wpm->width * wpm->height));
}

static void TM_StepAll(void);

/* Stages 0 to 13: Shift, the rectangle, the set dragged and deleted. */
static void TM_Step(void) {
    struct nk_vec2 p;
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0: {
        wpmFile_t const *wpm = ed.doc.wpm;
        T_EQ(TM_Records(LAYER_DOODADS), (uint32_t)TM_DOODADS);
        T_EQ(TM_Records(LAYER_UNITS), (uint32_t)TM_UNITS);
        FOR_LOOP(i, TM_DOODADS) memcpy(tm.doodads[i], Ed_Pos(LAYER_DOODADS, i), sizeof(tm.doodads[i]));
        FOR_LOOP(i, TM_UNITS) memcpy(tm.units[i], Ed_Pos(LAYER_UNITS, i), sizeof(tm.units[i]));
        tm.wpm = malloc((size_t)wpm->width * wpm->height);
        T_NOT_NULL(tm.wpm);
        if (tm.wpm) memcpy(tm.wpm, wpm->cells, (size_t)wpm->width * wpm->height);
        p = TM_At(LAYER_DOODADS, 2);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    }
    case 1: /* Shift and a click on another doodad: both */
        T_EQ(TM_Count(), 1u);
        p = TM_At(LAYER_DOODADS, 0);
        SDL_SetModState(KMOD_LSHIFT);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 2: /* and on it again: out */
        T_EQ(TM_Count(), 2u);
        T_ASSERT(TE_Selected(LAYER_DOODADS, 0) && TE_Selected(LAYER_DOODADS, 2));
        T_EQ(TM_Shown(), 2u);
        T_EQ(ed.doc.count, 0u); /* a click with Shift drags nothing */
        p = TM_At(LAYER_DOODADS, 0);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 3: { /* a rectangle from bare ground over units 0 to 4 */
        struct nk_vec2 const a = TM_At(LAYER_UNITS, 0), b = TM_At(LAYER_UNITS, 4), c = TM_At(LAYER_UNITS, 5);
        T_EQ(TM_Count(), 1u);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 2 && !TE_Selected(LAYER_DOODADS, 0));
        SDL_SetModState(KMOD_NONE);
        tm.rect = nk_rect(a.x - 12, a.y - 12, (b.x + c.x) / 2 - a.x + 12, b.y + 8 - a.y + 12);
        tm.cam[0] = ed.cam.pos.x, tm.cam[1] = ed.cam.pos.y, tm.in = 0;
        FOR_LOOP(i, TM_DOODADS) tm.in += TM_In(LAYER_DOODADS, i);
        FOR_LOOP(i, TM_UNITS) tm.in += TM_In(LAYER_UNITS, i);
        T_ASSERT(tm.in >= 5 && tm.in < TM_DOODADS + TM_UNITS);
        TE_Down(tm.rect.x, tm.rect.y), te.stage++;
        break;
    }
    case 4:
        T_EQ(TM_Count(), 0u); /* the press on bare ground let the doodad go */
        TE_Move(tm.rect.x + tm.rect.w, tm.rect.y + tm.rect.h), te.stage++;
        break;
    case 5: TE_Up(), te.stage++; break;
    case 6: /* what stood in it is selected, and the camera did not move; then a drag on one of the set */
        T_EQ(TM_Count(), tm.in);
        T_EQ(TM_Shown(), tm.in);
        FOR_LOOP(i, TM_UNITS) T_EQ(TE_Selected(LAYER_UNITS, i), i < 5);
        T_ASSERT(ed.cam.pos.x == tm.cam[0] && ed.cam.pos.y == tm.cam[1]);
        T_EQ(ed.doc.count, 0u);
        p = TM_At(LAYER_UNITS, 2);
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 7:
        T_EQ(TM_Count(), tm.in); /* a press on one of the set keeps the set */
        TE_Move(te.mx + TM_DRAG_X, te.my + TM_DRAG_Y), te.stage++;
        break;
    case 8: TE_Up(), te.stage++; break;
    case 9: /* all of them moved as far, in one edit */
        tm.moved[0] = Ed_Pos(LAYER_UNITS, 2)[0] - tm.units[2][0], tm.moved[1] = Ed_Pos(LAYER_UNITS, 2)[1] - tm.units[2][1];
        T_ASSERT(fabsf(tm.moved[0]) > 1 && fabsf(tm.moved[1]) > 1);
        T_EQ(ed.doc.count, 1u);
        T_EQ(TM_Count(), tm.in);
        TM_CheckPlaces(true);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 10: /* undone whole, the set still selected; Delete takes all of it */
        T_EQ(ed.doc.done, 0u);
        T_EQ(TM_Count(), tm.in);
        TM_CheckPlaces(false);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 11:
        T_EQ(TM_Records(LAYER_DOODADS) + TM_Records(LAYER_UNITS), TM_DOODADS + TM_UNITS - tm.in);
        T_EQ(TM_Records(LAYER_UNITS), 1u);
        T_ASSERT(ed.doc.done == 1 && ed.doc.count == 1);
        T_EQ(TM_Count(), 0u);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 12: /* one Undo brings every record back where it was, selected again */
        TM_CheckPlaces(false);
        T_EQ(TM_Count(), tm.in);
        FOR_LOOP(i, TM_UNITS) T_EQ(TE_Selected(LAYER_UNITS, i), i < 5);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 13:
        T_EQ(TM_Records(LAYER_UNITS), 1u);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    default: TM_StepAll(); break;
    }
}

/* Stages 14 on: Select All. */
static void TM_StepAll(void) {
    char label[64];
    switch (te.stage) {
    case 14: /* Select All from the Edit menu, under the terrain palette: both layers */
        TM_CheckPlaces(false);
        if (TE_Click(TE_Tagged("Bearbeiten-#", tm.tag, label, sizeof(label)))) te.stage++;
        break;
    case 15: if (TE_Click(TE_Tagged("Alles markieren-#", tm.tag, label, sizeof(label)))) te.stage++; break;
    case 16:
        T_EQ(TM_Count(), (uint32_t)(TM_DOODADS + TM_UNITS));
        T_EQ(TM_Shown(), (uint32_t)(TM_DOODADS + TM_UNITS));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 17:
        T_EQ(TM_Count(), 0u);
        T_EQ(TM_Shown(), 0u);
        TE_Key(SDLK_d, 0), te.stage++; /* the Doodad palette */
        break;
    case 18:
        T_EQ(edd.palette, PALETTE_DOODADS);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 19:
        T_EQ(TM_Count(), (uint32_t)TM_DOODADS);
        FOR_LOOP(i, TM_UNITS) T_ASSERT(!TE_Selected(LAYER_UNITS, i));
        TE_Key(SDLK_u, 0), te.stage++; /* the Unit palette */
        break;
    case 20: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 21:
        T_EQ(TM_Count(), (uint32_t)TM_UNITS);
        FOR_LOOP(i, TM_DOODADS) T_ASSERT(!TE_Selected(LAYER_DOODADS, i));
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 22: /* every unit gone in one edit, back in one */
        T_EQ(TM_Records(LAYER_UNITS), 0u);
        T_EQ(ed.doc.done, 1u);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 23:
        TM_CheckPlaces(false);
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* nothing to ask: every edit is undone */
        break;
    }
}

TEST(editor_multiselect, shift_a_rectangle_and_select_all_make_a_set_that_moves_and_deletes_as_one) {
    static struct { cstring_t expansion, map; char tag; } const editions[] = { { "0", TE_PATHING, 'R' }, { "1", TE_PATHING_TFT, 'X' } };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        memset(&tm, 0, sizeof(tm));
        tm.tag = editions[e].tag;
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        TE_Run(editions[e].map);
        T_EQ(te.stage, (uint32_t)TM_STAGES);
        SDL_SetModState(KMOD_NONE);
        free(tm.wpm);
    }
    Cvar_Set("fs_expansion", "0");
}
