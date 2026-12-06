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

/* The distance from which a circle of radius r on the ground around the target shows whole: across the window its
 * diameter takes the view's width at the target, up the window the view's height stretched by the camera's slant
 * (the cosine of its pitch: 1 looking straight down). */
static float Ed_FitDistance(float r) {
    float const aspect = ed.window.height ? (float)ed.window.width / ed.window.height : 1.0f;
    float const slant = fabsf(cosf(ed.cam.angles.x * (float)M_PI / 180));
    return r * MAX(slant, 1 / aspect) / tanf(ed.cam.fov * (float)M_PI / 360);
}

void Ed_CmdViewSelection(void) {
    float const *p = Ed_Pos(ed.sel.layer, (uint32_t)ed.sel.index);
    if (ed.sel.layer != LAYER_REGIONS) {
        ed.cam.pos = (vec2_t){ p[0], p[1] };
        return;
    }
    /* a region's position is its rectangle: left, bottom, right, top */
    ed.cam.pos = (vec2_t){ (p[0] + p[2]) / 2, (p[1] + p[3]) / 2 };
    ed.cam.dist = Ed_ClampZoom(ED_VIEWSEL_MARGIN * Ed_FitDistance(hypotf(p[2] - p[0], p[3] - p[1]) / 2));
}
