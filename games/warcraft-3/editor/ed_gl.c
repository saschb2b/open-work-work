/*
 * ed_gl.c - Nuklear's SDL2 + OpenGL 3 backend (vendor/nuklear/demo/sdl_opengl3) in the window's GL context, after the
 * renderer has drawn the map: the editor's draw lists reach the screen here and nowhere else. The test build puts a
 * stand-in in its place (games/warcraft-3/tests/test_editor.c) that bakes the same font without a GL context and
 * keeps each frame's texts and shapes.
 */
#include "ed_local.h"

/* The GL headers the renderer uses (renderer/r_local.h); the editor is not built for GLES
 * (games/warcraft-3/game.mk). */
#if defined(__APPLE__)
#include <OpenGL/gl3.h>
#elif defined(_WIN32)
#include <epoxy/gl.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#endif
#define NO_SDL_GLEXT /* the headers above declare the extensions; SDL's copy would declare them twice */
#ifndef __APPLE__
#define NK_SHADER_VERSION "#version 140\n" /* the renderer's GL 3.1 core context (renderer/r_main.c) */
#endif
#define NK_SDL_GL3_IMPLEMENTATION
#include "vendor/nuklear/demo/sdl_opengl3/nuklear_sdl_gl3.h"

#define ED_GL_VERTICES 65536 // vertices; the most the backend's 16-bit indices reach (ED_MAX_* budgets stay under it)
#define ED_GL_INDICES (ED_GL_VERTICES * 3) // indices; room for every vertex in three triangles

struct nk_context *EdGL_Init(struct nk_font_atlas **atlas) {
    struct nk_context *ctx = nk_sdl_init(SDL_GL_GetCurrentWindow());
    nk_sdl_font_stash_begin(atlas);
    return ctx;
}

void EdGL_FontDone(void) { nk_sdl_font_stash_end(); }

/* Shapes without anti-aliasing: an AA fringe doubles every overlay's vertices, and the editor draws thousands. */
void EdGL_Render(void) {
    nk_sdl_render(NK_ANTI_ALIASING_OFF, ED_GL_VERTICES * sizeof(struct nk_sdl_vertex), ED_GL_INDICES * sizeof(nk_draw_index));
}

void EdGL_Shutdown(void) { nk_sdl_shutdown(); }
