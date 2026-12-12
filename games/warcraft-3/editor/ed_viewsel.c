/*
 * ed_viewsel.c - World Editor's Edit > View Selection (docs/editor/view-selection.md): the view goes to what is
 * selected. A doodad, a unit or a camera comes to the middle of the view at the zoom the view has; a region comes to
 * the middle at the distance from which all of it shows, turned however the view is. The item is
 * WESTRING_MENU_VIEWSELECTION. TODO: World Editor 1.29.2's key for the command is in World Editor.exe, not in its
 * data; Home is not compared.
 */
#include "ed_viewsel.h"
#include "ed_control.h"
#include <math.h>

#define ED_VIEWSEL_MARGIN 1.25f // of the distance from which a region just fits: room for the palette and the bars
                                // over the map's edges, and for the region's outline and name
#define ED_VIEWALL_MARGIN 1.15f // margin around the entire map for View > View Entire Map

static char ed_viewall_label[ED_MAX_STRING];

void Ed_LoadViewEntireMap(stbIniCache_t const *ini) {
    Ed_Resolve(ini, "WESTRING_MENU_VIEWENTIREMAP", ed_viewall_label);
}

/* The distance from which a circle of radius r on the ground around the target shows whole: across the window its
 * diameter takes the view's width at the target, up the window the view's height stretched by the camera's slant
 * (the cosine of its pitch: 1 looking straight down). */
static float Ed_FitDistance(float r) {
    float const aspect = ed.window.height ? (float)ed.window.width / ed.window.height : 1.0f;
    float const slant = fabsf(cosf(ed.cam.angles.x * (float)M_PI / 180));
    return r * MAX(slant, 1 / aspect) / tanf(ed.cam.fov * (float)M_PI / 360);
}

void Ed_ViewRect(float const r[4]) {
    ed.cam.pos = (vec2_t){ (r[0] + r[2]) / 2, (r[1] + r[3]) / 2 };
    ed.cam.dist = Ed_ClampZoom(ED_VIEWSEL_MARGIN * Ed_FitDistance(hypotf(r[2] - r[0], r[3] - r[1]) / 2));
}

void Ed_CmdViewSelection(void) {
    float const *p = Ed_Pos(ed.sel.layer, (uint32_t)ed.sel.index);
    if (ed.sel.layer != LAYER_REGIONS) {
        ed.cam.pos = (vec2_t){ p[0], p[1] };
        return;
    }
    Ed_ViewRect(p); /* a region's position is its rectangle: left, bottom, right, top */
}

/* View > View Entire Map (WESTRING_MENU_VIEWENTIREMAP): center the camera on the open map at default pitch/yaw and
 * pull back far enough that all four map corners project inside the viewport (Ed_FarPlane scales dynamically). */
void Ed_CmdViewEntireMap(void) {
    if (!ed.doc.open) return;
    float rect[4];
    Ed_MapRect(rect);
    Ed_ResetCamera();
    float const aspect = ed.window.height ? (float)ed.window.width / ed.window.height : 1.0f;
    float const pitch = (360.0f - ed.cam.angles.x) * (float)M_PI / 180.0f;
    float const tan_half = tanf(ed.cam.fov * (float)M_PI / 360.0f);
    float const half_w = (rect[2] - rect[0]) * 0.5f, half_h = (rect[3] - rect[1]) * 0.5f;
    float const d_vert = half_h * (cosf(pitch) + sinf(pitch) / tan_half);
    float const d_horiz = half_h * cosf(pitch) + half_w / (aspect * tan_half);
    ed.cam.dist = MAX(ed.cam.dist, ED_VIEWALL_MARGIN * MAX(d_vert, d_horiz));
}

void Ed_ViewEntireMapMenu(void) {
    if (Ed_MenuRow(ed_viewall_label, "", ed.doc.open)) Ed_CmdViewEntireMap();
}
