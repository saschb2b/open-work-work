/*
 * ed_gl.c - modern OpenGL 3.1+ Nuklear device for the editor platform: 32-bit draw indices (NK_UINT_DRAW_INDEX ->
 * GL_UNSIGNED_INT), anti-aliased UI shapes/lines (NK_ANTI_ALIASING_ON) and dynamically grown CPU-side staging buffers
 * uploaded with glBufferData so dense overlays and high-DPI rounded panels never hit a 65k vertex cap.
 * The test build substitutes test_editor_gl.c without a GL context.
 */
#include "ed_local.h"
#include "ed_chrome.h"
#include "ed_model_view.h"
#include "ed_font.h"

#if defined(__APPLE__)
#include <OpenGL/gl3.h>
#define SDL_opengl_h_ /* gl3.h declares OpenGL 3.2 Core; SDL_opengl.h pulls in legacy gl.h and redefines GLAPI */
#define ED_GLSL_VER "#version 150\n"
#elif defined(_WIN32)
#include <epoxy/gl.h>
#define ED_GLSL_VER "#version 140\n"
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#define ED_GLSL_VER "#version 140\n"
#endif

#define ED_GL_SEGMENTS 24 // polygon segments for anti-aliased rounded corners and circles

typedef struct {
    float pos[2], uv[2];
    nk_byte col[4];
} edGlVert_t;

static struct {
    SDL_Window *win;
    struct nk_context ctx;
    struct nk_font_atlas atlas;
    struct nk_draw_null_texture null_tex;
    struct nk_buffer cmds, vbuf, ebuf;
    GLuint prog, vs, fs, vao, vbo, ebo, font_tex;
    GLint u_tex, u_proj, u_lift;
    uint64_t last_ms;
} gl;

static GLuint EdGL_Compile(GLenum stage, cstring_t src) {
    GLuint const s = glCreateShader(stage);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL), glCompileShader(s), glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) fprintf(stderr, "editor: GL shader stage 0x%x failed to compile\n", (unsigned)stage);
    return s;
}

static void EdGL_CreateDevice(void) {
    static cstring_t const vert_src =
        ED_GLSL_VER
        "uniform mat4 ProjMtx;\n"
        "in vec2 Position;\n"
        "in vec2 TexCoord;\n"
        "in vec4 Color;\n"
        "out vec2 Frag_UV;\n"
        "out vec4 Frag_Color;\n"
        "void main() { Frag_UV = TexCoord; Frag_Color = Color; gl_Position = ProjMtx * vec4(Position, 0.0, 1.0); }\n";
    /* Lift raises a texel's HSL lightness L to Lift + (1 - Lift) * L by adding the same amount to r, g and b, which
     * keeps its hue and chroma: black strokes turn grey, white stays white (Ed_IconLift; 0 draws the texel as is). */
    static cstring_t const frag_src =
        ED_GLSL_VER
        "uniform sampler2D Texture;\n"
        "uniform float Lift;\n"
        "in vec2 Frag_UV;\n"
        "in vec4 Frag_Color;\n"
        "out vec4 Out_Color;\n"
        "void main() {\n"
        "    vec4 c = texture(Texture, Frag_UV);\n"
        "    float l = (max(max(c.r, c.g), c.b) + min(min(c.r, c.g), c.b)) * 0.5;\n"
        "    c.rgb = clamp(c.rgb + Lift * (1.0 - l), 0.0, 1.0);\n"
        "    Out_Color = Frag_Color * c;\n"
        "}\n";
    nk_buffer_init_default(&gl.cmds);
    nk_buffer_init_default(&gl.vbuf);
    nk_buffer_init_default(&gl.ebuf);
    gl.prog = glCreateProgram();
    gl.vs = EdGL_Compile(GL_VERTEX_SHADER, vert_src);
    gl.fs = EdGL_Compile(GL_FRAGMENT_SHADER, frag_src);
    glAttachShader(gl.prog, gl.vs), glAttachShader(gl.prog, gl.fs), glLinkProgram(gl.prog);
    GLint linked = 0;
    glGetProgramiv(gl.prog, GL_LINK_STATUS, &linked);
    if (!linked) fprintf(stderr, "editor: GL program failed to link\n");
    gl.u_tex = glGetUniformLocation(gl.prog, "Texture");
    gl.u_proj = glGetUniformLocation(gl.prog, "ProjMtx");
    gl.u_lift = glGetUniformLocation(gl.prog, "Lift");
    GLint const a_pos = glGetAttribLocation(gl.prog, "Position");
    GLint const a_uv = glGetAttribLocation(gl.prog, "TexCoord");
    GLint const a_col = glGetAttribLocation(gl.prog, "Color");
    glGenVertexArrays(1, &gl.vao), glGenBuffers(1, &gl.vbo), glGenBuffers(1, &gl.ebo);
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gl.vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl.ebo);
    GLsizei const stride = (GLsizei)sizeof(edGlVert_t);
    glEnableVertexAttribArray((GLuint)a_pos);
    glEnableVertexAttribArray((GLuint)a_uv);
    glEnableVertexAttribArray((GLuint)a_col);
    glVertexAttribPointer((GLuint)a_pos, 2, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(edGlVert_t, pos));
    glVertexAttribPointer((GLuint)a_uv, 2, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(edGlVert_t, uv));
    glVertexAttribPointer((GLuint)a_col, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (void *)offsetof(edGlVert_t, col));
    glBindVertexArray(0), glBindBuffer(GL_ARRAY_BUFFER, 0), glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

struct nk_context *EdGL_Init(void) {
    memset(&gl, 0, sizeof(gl));
    gl.win = SDL_GL_GetCurrentWindow();
    gl.last_ms = SDL_GetTicks64();
    nk_init_default(&gl.ctx, NULL);
    EdGL_CreateDevice();
    nk_font_atlas_init_default(&gl.atlas);
    return &gl.ctx;
}

struct nk_font_atlas *EdGL_FontBegin(void) {
    nk_font_atlas_clear(&gl.atlas);
    nk_font_atlas_init_default(&gl.atlas);
    nk_font_atlas_begin(&gl.atlas);
    if (gl.font_tex) glDeleteTextures(1, &gl.font_tex), gl.font_tex = 0;
    return &gl.atlas;
}

void EdGL_FontDone(void) {
    int w = 0, h = 0;
    void const *img = nk_font_atlas_bake(&gl.atlas, &w, &h, NK_FONT_ATLAS_RGBA32);
    glGenTextures(1, &gl.font_tex);
    glBindTexture(GL_TEXTURE_2D, gl.font_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
    glBindTexture(GL_TEXTURE_2D, 0);
    nk_font_atlas_end(&gl.atlas, nk_handle_id((int)gl.font_tex), &gl.null_tex);
}

/* The state the UI's triangles draw with, set before the first and again after a model view (ed_model_view.c), whose
 * render leaves the renderer's program, buffers, depth test and viewport bound. */
static void EdGL_State(GLfloat const *ortho, int dw, int dh) {
    glViewport(0, 0, dw, dh);
    glEnable(GL_BLEND), glBlendEquation(GL_FUNC_ADD), glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE), glDisable(GL_DEPTH_TEST), glEnable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(gl.prog);
    glUniform1i(gl.u_tex, 0);
    glUniformMatrix4fv(gl.u_proj, 1, GL_FALSE, ortho);
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gl.vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl.ebo);
}

void EdGL_Render(void) {
    static struct nk_draw_vertex_layout_element const layout[] = {
        { NK_VERTEX_POSITION, NK_FORMAT_FLOAT, NK_OFFSETOF(edGlVert_t, pos) },
        { NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, NK_OFFSETOF(edGlVert_t, uv) },
        { NK_VERTEX_COLOR, NK_FORMAT_R8G8B8A8, NK_OFFSETOF(edGlVert_t, col) },
        { NK_VERTEX_LAYOUT_END }
    };
    uint64_t const now = SDL_GetTicks64();
    gl.ctx.delta_time_seconds = (float)(now - gl.last_ms) / 1000.0f, gl.last_ms = now;
    /* The drawable in editor pixels at Ed_DevicePixels each, not ed.window, which is whole editor pixels: at 150% a
     * window of 1001 pixels is 667 of them, and drawing 667 over 1001 pixels put no texel on a device pixel. */
    int dw = MAX(1, (int)(ed.window.width * ed.scale)), dh = MAX(1, (int)(ed.window.height * ed.scale));
    if (gl.win) SDL_GL_GetDrawableSize(gl.win, &dw, &dh);
    float const r = Ed_DevicePixels(), w = (float)dw / r, h = (float)dh / r;
    GLfloat const ortho[16] = {
        2.0f / w, 0.0f, 0.0f, 0.0f,
        0.0f, -2.0f / h, 0.0f, 0.0f,
        0.0f, 0.0f, -1.0f, 0.0f,
        -1.0f, 1.0f, 0.0f, 1.0f,
    };
    struct nk_convert_config cfg = {
        .vertex_layout = layout,
        .vertex_size = sizeof(edGlVert_t),
        .vertex_alignment = NK_ALIGNOF(edGlVert_t),
        .tex_null = gl.null_tex,
        .circle_segment_count = ED_GL_SEGMENTS,
        .curve_segment_count = ED_GL_SEGMENTS,
        .arc_segment_count = ED_GL_SEGMENTS,
        .global_alpha = 1.0f,
        .shape_AA = NK_ANTI_ALIASING_ON,
        .line_AA = NK_ANTI_ALIASING_ON,
    };
    nk_buffer_clear(&gl.cmds), nk_buffer_clear(&gl.vbuf), nk_buffer_clear(&gl.ebuf);
    nk_convert(&gl.ctx, &gl.cmds, &gl.vbuf, &gl.ebuf, &cfg);
    Ed_SnapVerts(gl.vbuf.memory.ptr, gl.vbuf.needed / sizeof(edGlVert_t), sizeof(edGlVert_t), gl.null_tex.uv, r);
    EdGL_State(ortho, dw, dh);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)gl.vbuf.needed, gl.vbuf.memory.ptr, GL_STREAM_DRAW);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)gl.ebuf.needed, gl.ebuf.memory.ptr, GL_STREAM_DRAW);
    struct nk_draw_command const *cmd;
    nk_draw_index const *off = NULL;
    nk_draw_foreach(cmd, &gl.ctx, &gl.cmds) {
        if (!cmd->elem_count) continue;
        glScissor((GLint)(cmd->clip_rect.x * r), (GLint)((h - (cmd->clip_rect.y + cmd->clip_rect.h)) * r),
                  (GLint)(cmd->clip_rect.w * r), (GLint)(cmd->clip_rect.h * r));
        /* a model view's marker: the renderer draws the model where its quad would be, and the UI goes on after it.
         * The depth the world left there is cleared first: the view's own clears only for an entity camera, and the
         * terrain under a window hid most of a model behind it */
        if (Ed_ModelViewMarker((uint32_t)cmd->texture.id)) {
            glDepthMask(GL_TRUE), glClear(GL_DEPTH_BUFFER_BIT);
            Ed_ModelViewRender((uint32_t)cmd->texture.id, nk_rect(cmd->clip_rect.x, cmd->clip_rect.y, cmd->clip_rect.w, cmd->clip_rect.h));
            EdGL_State(ortho, dw, dh), off += cmd->elem_count;
            continue;
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)cmd->texture.id);
        glUniform1f(gl.u_lift, Ed_IconLift(cmd->texture.id));
        glDrawElements(GL_TRIANGLES, (GLsizei)cmd->elem_count, GL_UNSIGNED_INT, off);
        off += cmd->elem_count;
    }
    nk_clear(&gl.ctx);
    glUseProgram(0), glBindVertexArray(0), glBindBuffer(GL_ARRAY_BUFFER, 0), glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glDisable(GL_SCISSOR_TEST), glDisable(GL_BLEND);
}

void EdGL_Shutdown(void) {
    nk_font_atlas_clear(&gl.atlas);
    nk_free(&gl.ctx);
    glDetachShader(gl.prog, gl.vs), glDetachShader(gl.prog, gl.fs);
    glDeleteShader(gl.vs), glDeleteShader(gl.fs), glDeleteProgram(gl.prog);
    glDeleteTextures(1, &gl.font_tex);
    glDeleteBuffers(1, &gl.vbo), glDeleteBuffers(1, &gl.ebo), glDeleteVertexArrays(1, &gl.vao);
    nk_buffer_free(&gl.cmds), nk_buffer_free(&gl.vbuf), nk_buffer_free(&gl.ebuf);
    memset(&gl, 0, sizeof(gl));
}

uint32_t EdGL_Picture(uint32_t id, uint8_t const *rgba, uint32_t width, uint32_t height) {
    GLuint tex = id;
    if (!tex) glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    /* mipmapped: the minimap's 256 pixels are drawn over 192 at 100%, where GL_LINEAR alone skipped texels and its
     * roads and cliffs shimmered as the picture was built again */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

float EdGL_Density(void) {
    int ww = 0, wh = 0, dw = 0, dh = 0;
    if (gl.win) SDL_GetWindowSize(gl.win, &ww, &wh), SDL_GL_GetDrawableSize(gl.win, &dw, &dh);
    return ww > 0 && dw > 0 ? (float)dw / (float)ww : 1.0f;
}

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
