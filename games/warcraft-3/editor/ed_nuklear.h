/*
 * ed_nuklear.h - WC3 editor bridge to the game-neutral Nuklear config (editor/edp_nk.h) and GL device entry points.
 */
#ifndef ed_nuklear_h
#define ed_nuklear_h

#include "editor/edp_nk.h"

/* ed_gl.c, or the test build's stand-in: Nuklear's device. */
struct nk_context *EdGL_Init(struct nk_font_atlas **atlas);
void EdGL_FontDone(void);
void EdGL_Render(void);
void EdGL_Shutdown(void);
/* A picture of the editor's own making as a texture Nuklear draws (nk_image_id): RGBA rows from the top into the
 * texture id, or into a new one for id 0. The texture's id. It lives as long as the GL context. */
uint32_t EdGL_Picture(uint32_t id, uint8_t const *rgba, uint32_t width, uint32_t height);
/* The desktop's UI scale: window pixels per editor pixel, 1 where the system scales the window itself. */
float EdGL_Scale(void);
#define ED_MAX_SCALE 4.0f // window pixels per editor pixel; the most ed_scale takes: past 400% the bars leave no map

#endif
