/*
 * test_editor_font.c - the editor's text drawn texel for device pixel (games/warcraft-3/editor/ed_font.c,
 * docs/editor/ui-scale.md): the font is baked at ED_FONT_SIZE times the device pixels an editor pixel covers, the UI
 * scale times the drawable's pixels per window pixel (te.density, a Retina screen's 2), and baked again when that
 * changes, while the layout stays in editor pixels; glyph and picture corners land on whole device pixels.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_font.h"

#define TF_MAP "Maps\\Codec\\RoC.w3m"
#define TF_STATUS "Maps\\Codec\\RoC.w3m   Doodads-R: 3" // the status bar's start once the map is open

static float tf_width; /* the status text's width before the density changed, in editor pixels */

static teText_t const *TF_Status(void) {
    FOR_LOOP(i, te.num_texts) if (!strncmp(te.texts[i].text, TF_STATUS, strlen(TF_STATUS))) return &te.texts[i];
    return NULL;
}

/* At 150% on a screen of two drawable pixels per window pixel an editor pixel is three device pixels: the glyphs are
 * baked at 39, laid out at 13, and the layout is the window's pixels over 1.5. */
static void TF_StepRetina(void) {
    if (!TF_Status()) return;
    T_EQ(Ed_FontPixels(), ED_FONT_SIZE * 3.0f);
    T_ASSERT(ed.nk->style.font->height == ED_FONT_SIZE);
    T_EQ(ed.window.width, (uint32_t)(TE_WINDOW_W / 1.5f));
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

TEST(editor, font_bakes_at_device_pixels) {
    TE_Begin(TF_StepRetina);
    te.density = 2;
    Cvar_Set("ed_scale", "1.5");
    TE_Run(TF_MAP);
    Cvar_Set("ed_scale", "0");
    T_EQ(te.stage, 1u);
}

/* The window moves to a screen of twice the density: the next frame's font is baked at 26, the layout keeps its
 * editor pixels and the status text keeps its width within the rounding of the advances baked at the new size. */
static void TF_StepMoved(void) {
    teText_t const *t = TF_Status();
    switch (te.stage) {
    case 0:
        if (!t) break;
        T_EQ(Ed_FontPixels(), (float)ED_FONT_SIZE);
        tf_width = t->rect.w, te.density = 2, te.wait = 1, te.stage++;
        break;
    case 1:
        T_NOT_NULL(t);
        T_EQ(Ed_FontPixels(), ED_FONT_SIZE * 2.0f);
        T_ASSERT(ed.nk->style.font->height == ED_FONT_SIZE);
        T_EQ(ed.window.width, (uint32_t)TE_WINDOW_W);
        T_ASSERT(fabsf(t->rect.w - tf_width) <= tf_width * 0.05f);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, font_bakes_again_when_the_density_changes) {
    TE_Begin(TF_StepMoved);
    TE_Run(TF_MAP);
    T_EQ(te.stage, 2u);
}

typedef struct {
    float pos[2], uv[2];
    nk_byte col[4];
} tfVert_t;

/* A label in a window at a fractional place, through Nuklear's converter, snapped at 1.5 device pixels per editor
 * pixel: every textured corner (a glyph's) is on a whole device pixel, the untextured ones (the window's fill, whose
 * corners anti-aliasing places) are where Nuklear put them. */
static void TF_StepSnap(void) {
    static struct nk_draw_vertex_layout_element const layout[] = {
        { NK_VERTEX_POSITION, NK_FORMAT_FLOAT, NK_OFFSETOF(tfVert_t, pos) },
        { NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, NK_OFFSETOF(tfVert_t, uv) },
        { NK_VERTEX_COLOR, NK_FORMAT_R8G8B8A8, NK_OFFSETOF(tfVert_t, col) },
        { NK_VERTEX_LAYOUT_END }
    };
    struct nk_draw_null_texture const null = { nk_handle_id(0), { 2, 2 } }; /* off the atlas: no glyph has it */
    struct nk_context ctx;
    struct nk_buffer cmds, vbuf, ebuf;
    uint32_t glyph = 0, shape = 0;
    if (!TF_Status()) return;
    nk_init_default(&ctx, ed.nk->style.font);
    if (nk_begin(&ctx, "snap", nk_rect(10.3f, 7.7f, 220.4f, 60.2f), NK_WINDOW_NO_SCROLLBAR)) {
        nk_layout_row_dynamic(&ctx, 20.3f, 1);
        nk_label(&ctx, "Sharp text, 1.5", NK_TEXT_LEFT);
    }
    nk_end(&ctx);
    nk_buffer_init_default(&cmds), nk_buffer_init_default(&vbuf), nk_buffer_init_default(&ebuf);
    struct nk_convert_config const cfg = { .vertex_layout = layout, .vertex_size = sizeof(tfVert_t),
                                           .vertex_alignment = NK_ALIGNOF(tfVert_t), .tex_null = null,
                                           .circle_segment_count = 8, .curve_segment_count = 8,
                                           .arc_segment_count = 8, .global_alpha = 1.0f,
                                           .shape_AA = NK_ANTI_ALIASING_ON, .line_AA = NK_ANTI_ALIASING_ON };
    T_EQ(nk_convert(&ctx, &cmds, &vbuf, &ebuf, &cfg), NK_CONVERT_SUCCESS);
    size_t const n = vbuf.needed / sizeof(tfVert_t);
    tfVert_t *v = vbuf.memory.ptr, *before = malloc(vbuf.needed);
    memcpy(before, v, vbuf.needed);
    Ed_SnapVerts(v, n, sizeof(tfVert_t), null.uv, 1.5f);
    FOR_LOOP(i, n) {
        bool const plain = v[i].uv[0] == null.uv.x && v[i].uv[1] == null.uv.y;
        FOR_LOOP(k, 2) {
            float const d = v[i].pos[k] * 1.5f;
            if (plain) T_ASSERT(v[i].pos[k] == before[i].pos[k]);
            else T_ASSERT(fabsf(d - roundf(d)) < 1e-3f);
        }
        plain ? shape++ : glyph++;
    }
    T_ASSERT(glyph >= 4 * 10 && shape > 0); /* the label's glyphs and the window's fill */
    free(before);
    nk_buffer_free(&cmds), nk_buffer_free(&vbuf), nk_buffer_free(&ebuf), nk_free(&ctx);
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

TEST(editor, font_glyphs_land_on_device_pixels) {
    TE_Begin(TF_StepSnap);
    TE_Run(TF_MAP);
    T_EQ(te.stage, 1u);
}
