/*
 * ed_symcentre.c - the Symmetry tool's centre picked with the eyedropper (docs/editor/symmetry.md): a melee map's
 * bases need not mirror about the middle of the terrain (a map with a sea strip or an uneven boundary has its fair
 * axis elsewhere), and World Editor 1.29.2 has no whole-map symmetry to take one from. Pick Symmetry Centre (the
 * Advanced menu, the Command Palette, ed_symmetry centre) makes the next press on the map the centre, snapped to the
 * nearest vertex so every mirror and turn maps vertices onto vertices; Reset Symmetry Centre goes back to the map's.
 */
#include "ed_symcentre.h"
#include "ed_sym.h"
#include "ed_view.h"
#include "editor/edp_cmd.h"
#include "editor/edp_ui.h"
#include <math.h>

#define ED_SC_TOAST 128 // bytes; the toast that says where the centre went

/* The picked centre: its vertex, the terrain it was picked on (its size too: a resize keeps the struct), and whether
 * the next press on the map picks it. */
static struct {
    bool picked, picking;
    int32_t vert[2];
    w3eFile_t const *w3e;
    uint32_t size[2];
} edsc;

/* Whether the picked centre is the open map's: picked on this terrain at this size. */
static bool Ed_SymCentreHere(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    return edsc.picked && ed.doc.open && w3e && edsc.w3e == w3e && edsc.size[0] == w3e->width && edsc.size[1] == w3e->height;
}

bool Ed_SymSnap(float x, float y, int32_t vert[2]) {
    w3eFile_t const *w3e = ed.doc.w3e;
    float const at[2] = { x, y };
    if (!ed.doc.open || !w3e) return false;
    uint32_t const n[2] = { w3e->width, w3e->height };
    FOR_LOOP(i, 2) {
        float const v = roundf((at[i] - w3e->center[i]) / TILE_SIZE);
        if (v < 0 || v > (float)(n[i] - 1)) return false;
        vert[i] = (int32_t)v;
    }
    return true;
}

bool Ed_SymCentre(float x, float y) {
    int32_t vert[2];
    if (!Ed_SymSnap(x, y, vert)) return false;
    memcpy(edsc.vert, vert, sizeof(vert));
    edsc.picked = true, edsc.w3e = ed.doc.w3e, edsc.size[0] = ed.doc.w3e->width, edsc.size[1] = ed.doc.w3e->height;
    return true;
}

void Ed_SymCentreReset(void) { edsc.picked = false; }

bool Ed_SymCentreHalf(int32_t half[2]) {
    bool const here = Ed_SymCentreHere();
    half[0] = here ? 2 * edsc.vert[0] : (int32_t)ed.doc.w3e->width - 1;
    half[1] = here ? 2 * edsc.vert[1] : (int32_t)ed.doc.w3e->height - 1;
    return here;
}

void Ed_SymPickArm(void) {
    if (!ed.doc.open || !ed.doc.w3e) return;
    Ed_SymTakePointer();
    edsc.picking = true;
    Edp_Toast(EDP_TOAST_INFO, "Click the symmetry centre on the map; Esc cancels");
}

/* Picking while no other tool took the pointer since. */
bool Ed_SymPicking(void) {
    if (!ed.doc.open || Ed_SymOthers()) edsc.picking = false;
    return edsc.picking;
}

void Ed_SymCentreCancel(void) { edsc.picking = false; }

/* A left press while picking: the centre at the vertex under the pointer; a press off the map keeps picking. */
bool Ed_SymCentrePress(SDL_Event const *e) {
    char text[ED_SC_TOAST];
    vec3_t hit;
    if (e->button.button != SDL_BUTTON_LEFT || !Ed_SymPicking()) return false;
    if (!Ed_Trace(e->button.x, e->button.y, &hit) || !Ed_SymCentre(hit.x, hit.y)) return true;
    edsc.picking = false;
    snprintf(text, sizeof(text), "Symmetry centre at %.0f, %.0f", ed.doc.w3e->center[0] + edsc.vert[0] * TILE_SIZE,
             ed.doc.w3e->center[1] + edsc.vert[1] * TILE_SIZE);
    Edp_Toast(EDP_TOAST_INFO, text);
    return true;
}

static bool Ed_SymCentreCanPick(void *user) { return (void)user, ed.doc.open && ed.doc.w3e && !Ed_ScriptShown(); }
static bool Ed_SymCentreCanReset(void *user) { return (void)user, Ed_SymCentreHere(); }
static void Ed_SymCentrePickCmd(void *user) { (void)user, Ed_SymPickArm(); }
static void Ed_SymCentreResetCmd(void *user) { (void)user, Ed_SymCentreReset(); }

/* The rows and entries; English, World Editor having no strings for them. */
static struct {
    cstring_t id, label;
    void (*run)(void *user);
    bool (*can)(void *user);
} const ed_sc_cmds[ED_SYM_CENTRE_ROWS] = {
    { "sym.centre", "Pick Symmetry Centre", Ed_SymCentrePickCmd, Ed_SymCentreCanPick },
    { "sym.centre_reset", "Reset Symmetry Centre", Ed_SymCentreResetCmd, Ed_SymCentreCanReset },
};

void Ed_SymCentreMenu(void) {
    FOR_LOOP(i, ED_SYM_CENTRE_ROWS) {
        if (Ed_MenuRow(ed_sc_cmds[i].label, "", ed_sc_cmds[i].can(NULL))) ed_sc_cmds[i].run(NULL);
    }
}

void Ed_SymCentreInit(void) {
    memset(&edsc, 0, sizeof(edsc));
    FOR_LOOP(i, ED_SYM_CENTRE_ROWS) {
        edpCmd_t cmd = { .run = ed_sc_cmds[i].run, .can = ed_sc_cmds[i].can };
        snprintf(cmd.id, sizeof(cmd.id), "%s", ed_sc_cmds[i].id);
        snprintf(cmd.category, sizeof(cmd.category), "Symmetry");
        snprintf(cmd.label, sizeof(cmd.label), "%s", ed_sc_cmds[i].label);
        Edp_CmdRegister(&cmd);
    }
}
