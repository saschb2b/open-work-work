/*
 * ed_view.h - the editor's viewport (ed_view.c, docs/editor/shell.md): the camera, a frame of the map with its
 * overlays, the pointer's events on it, the end of a drag, and a world point projected onto the screen. ed_local.h
 * includes it; ed_main.c runs the frame and the events, ed_doc.c resets the camera on open and ends a drag on an
 * edit, the palettes and ed_control.c project their marks.
 */
#ifndef ed_view_h
#define ed_view_h

#include <SDL2/SDL.h>
#include "common/shared.h"
#include "ed_nuklear.h"

void Ed_ResetCamera(void);
void Ed_ViewFrame(uint32_t msec);
void Ed_ViewEvent(SDL_Event const *event);
void Ed_EndDrag(void);
bool Ed_Project(float x, float y, float z, struct nk_vec2 *out);
bool Ed_GroundQuad(struct nk_command_buffer *out, float const rect[4], struct nk_color color);
/* The ground under an editor pixel of the last frame's view; the renderer traces window pixels (ed.scale apart). */
bool Ed_Trace(float x, float y, vec3_t *hit);

#endif
