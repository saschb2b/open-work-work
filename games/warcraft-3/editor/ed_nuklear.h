/*
 * ed_nuklear.h - WC3 editor bridge to the game-neutral Nuklear config (editor/edp_nk.h) and GL device entry points.
 */
#ifndef ed_nuklear_h
#define ed_nuklear_h

#include "editor/edp_nk.h"

/* ed_gl.c, or the test build's stand-in: Nuklear's device. */
struct nk_context *EdGL_Init(void);
/* A new font atlas to add the font to, the one before and its texture freed; EdGL_FontDone bakes and uploads it. */
struct nk_font_atlas *EdGL_FontBegin(void);
void EdGL_FontDone(void);
/* The drawable's pixels per window pixel: 2 on a Retina screen, 1 where the drawable is the window. */
float EdGL_Density(void);
void EdGL_Render(void);
void EdGL_Shutdown(void);
/* A picture of the editor's own making as a texture Nuklear draws (nk_image_id): RGBA rows from the top into the
 * texture id, or into a new one for id 0. The texture's id. It lives as long as the GL context. */
uint32_t EdGL_Picture(uint32_t id, uint8_t const *rgba, uint32_t width, uint32_t height);
/* The desktop's UI scale: window pixels per editor pixel, 1 where the system scales the window itself. */
float EdGL_Scale(void);
#define ED_MAX_SCALE 4.0f // window pixels per editor pixel; the most ed_scale takes: past 400% the bars leave no map

#endif
