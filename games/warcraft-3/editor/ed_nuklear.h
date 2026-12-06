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
#define NK_INPUT_MAX 1024 // bytes of typed text one frame keeps; Nuklear's 16 dropped the rest of a word or a line
                          // ed_type (client/cl_editor_input.c) hands in, and of a fast typist; the rest is logged
#include "vendor/nuklear/src/nuklear.h"

/* ed_gl.c, or the test build's stand-in: Nuklear's device. */
struct nk_context *EdGL_Init(struct nk_font_atlas **atlas);
void EdGL_FontDone(void);
void EdGL_Render(void);
void EdGL_Shutdown(void);
/* The desktop's UI scale: window pixels per editor pixel, 1 where the system scales the window itself. */
float EdGL_Scale(void);
#define ED_MAX_SCALE 4.0f // window pixels per editor pixel; the most ed_scale takes: past 400% the bars leave no map

#endif
