/*
 * ed_nuklear.h - the one Nuklear configuration every editor file shares (vendor/nuklear/README.md). Nuklear draws the
 * editor's menus, dialogs and map overlays; ed_nuklear.c holds its implementation and ed_gl.c its SDL2 + OpenGL 3
 * backend.
 */
#ifndef ed_nuklear_h
#define ed_nuklear_h

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_BOOL
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#include "vendor/nuklear/src/nuklear.h"

/* ed_gl.c, or the test build's stand-in: Nuklear's device. */
struct nk_context *EdGL_Init(struct nk_font_atlas **atlas);
void EdGL_FontDone(void);
void EdGL_Render(void);
void EdGL_Shutdown(void);

#endif
