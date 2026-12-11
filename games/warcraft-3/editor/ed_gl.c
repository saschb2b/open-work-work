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
#define SDL_opengl_h_ /* gl3.h declares OpenGL 3.2 Core; SDL_opengl.h pulls in legacy gl.h and redefines GLAPI */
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
/* Nuklear lays out in editor pixels (ed.window, ed_main.c); the backend maps them onto the whole drawable. */
#define NK_SDL_WINDOW_SIZE(win, w, h) (*(w) = (int)ed.window.width, *(h) = (int)ed.window.height)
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

uint32_t EdGL_Picture(uint32_t id, uint8_t const *rgba, uint32_t width, uint32_t height) {
    GLuint tex = id;
    if (!tex) glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

/* The desktop's UI scale. X11 leaves scaling to each program and names the desktop's choice in the Xft.dpi resource
 * (GNOME and KDE write 192 at 200%, also for X programs under Wayland); SDL2's display DPI is the panel's physical one
 * instead (261 on a 2880x1920 13-inch panel at 200%). libX11 is the one SDL itself loaded, looked up by name so the
 * module links no X library. Wayland and macOS hand a larger drawable and Windows stretches a program that does not
 * declare its DPI: 1 there, and 1 (logged) when X11 names no Xft.dpi. */
float EdGL_Scale(void) {
    float dpi = 0;
#if !defined(_WIN32) && !defined(__APPLE__)
    void *x11 = !strcmp(SDL_GetCurrentVideoDriver(), "x11") ? SDL_LoadObject("libX11.so.6") : NULL;
    void *(*xopen)(char const *) = x11 ? (void *(*)(char const *))SDL_LoadFunction(x11, "XOpenDisplay") : NULL;
    char *(*xres)(void *) = x11 ? (char *(*)(void *))SDL_LoadFunction(x11, "XResourceManagerString") : NULL;
    int (*xclose)(void *) = x11 ? (int (*)(void *))SDL_LoadFunction(x11, "XCloseDisplay") : NULL;
    void *dpy = xopen && xres && xclose ? xopen(NULL) : NULL;
    char const *db = dpy ? xres(dpy) : NULL, *at = db ? strstr(db, "Xft.dpi:") : NULL;
    if (at) sscanf(at, "Xft.dpi: %f", &dpi);
    if (dpy) xclose(dpy);
    if (x11) SDL_UnloadObject(x11);
    if (x11 && dpi <= 0) fprintf(stderr, "editor: X11 names no Xft.dpi: drawing at 100%% (ed_scale sets a scale)\n");
#endif
    return dpi > 0 ? dpi / 96.0f : 1.0f;
}
