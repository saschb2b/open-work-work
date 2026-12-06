/*
 * ed_control.h - scripted control in world units (ed_control.c, docs/editor/scripted-control.md): the console commands
 * only the editor can answer, because only it knows the view, and what they use of the viewport (ed_view.c). The
 * host's input commands, pixels and keys, are client/cl_editor_input.c's.
 */
#ifndef ed_control_h
#define ed_control_h

#include "ed_local.h"

#define ED_STROKE_STEP 64.0f // world units; the farthest ed_stroke moves the pointer between two frames: half a tile,
                             // so the smallest brush (the vertex nearest the pointer) misses no vertex along the path
#define ED_STROKE_MOVES 1024 // pointer moves one ed_stroke makes at most: a 256-tile map's diagonal is 724 at
                             // ED_STROKE_STEP; a longer path is refused (logged)
#define ED_STROKE_LINE 24    // bytes; one "ed_move x y" line the stroke hands the host, its pixels five digits each

/* ed_control.c: the commands, added at Init and removed at Shutdown through the host's import; ed_state's line. */
void Ed_ControlInit(void);
void Ed_ControlShutdown(void);
void Ed_StateLine(char *out, size_t size);

/* ed_view.c: the map's extent in world units (west, south, east, north); the camera's target and distance, false
 * (logged) when the distance is outside the wheel's zoom. */
void Ed_MapRect(float out[4]);
bool Ed_SetCamera(float x, float y, float dist);
float Ed_ClampZoom(float dist); /* a distance brought inside the wheel's zoom */

#endif
