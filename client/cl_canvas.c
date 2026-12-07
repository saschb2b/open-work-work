/*
 * cl_canvas.c — UI canvas: the layer between SDL window geometry and everything drawn in authored UI units.
 *
 * Owns the scene the renderer projects, the HUD root the layout solver anchors to and the pointer mapping
 * (docs/architecture/ui-canvas.md).  Window changes re-resolve the canvas immediately, so every frame lays out
 * against the current window and nothing is remounted during an interactive resize.  The server is never told:
 * what it authors does not depend on the window.
 */
#include "client.h"
#include "common/ui_canvas.h"

static uiCanvas_t canvas; // canvas for the current window; drives layout, projection and input every frame

static cstring_t const canvas_policy_names[] = { "stretch", "expand", "expand-center" };

static void CL_CanvasPush(void) { re.SetUIScene(&canvas.scene); }

/* The mounted archives decide the policy; an edition switch changes which archives are visible, so
 * CL_RebuildMenu resolves again. */
void CL_CanvasResolvePolicy(void) {
    UICANVASPOLICY policy = CL_GameCanvasPolicy();
    if (policy != canvas.policy) fprintf(stderr, "UI canvas: %s policy\n", canvas_policy_names[policy]);
    canvas = UI_ResolveCanvas(canvas.window, policy);
    CL_CanvasPush();
}

void CL_CanvasInit(void) {
    canvas = UI_ResolveCanvas(re.GetWindowSize(), CL_GameCanvasPolicy());
    fprintf(stderr, "UI canvas: %s policy\n", canvas_policy_names[canvas.policy]);
    CL_CanvasPush();
}

/* Re-resolve against the current window and hand the scene to the renderer.  SDL window events call it inside
 * CL_Input, before the same poll pass delivers the mouse events that hit-test against the canvas; the client
 * frame calls it too, for sizes that change without an event (vid_apply, platforms that resize silently).  A
 * zero-sized (minimized or not yet mapped) window keeps the last canvas so layout and input never see a
 * degenerate scene. */
void CL_CanvasWindowChanged(void) {
    size2_t window = re.GetWindowSize();
    if (!window.width || !window.height) return;
    canvas = UI_ResolveCanvas(window, canvas.policy);
    CL_CanvasPush();
}

uiCanvas_t const *CL_Canvas(void) { return &canvas; }
