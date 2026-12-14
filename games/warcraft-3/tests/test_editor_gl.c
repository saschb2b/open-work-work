/*
 * test_editor_gl.c - the editor's Nuklear device in the test build (games/warcraft-3/editor/ed_gl.c's stand-in): no GL;
 * the font is baked without a context (again when te.density changes), and each frame's texts, squares, outlines,
 * images and shapes are kept in te for the hand to read (test_editor.h), then cleared. The desktop's UI scale and the
 * drawable's density are the ones a test sets.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_chrome.h"

struct nk_context te_nk;
static struct nk_font_atlas te_atlas;

/* ed_gl.c's device: no GL, the frame's commands are kept for the hand to read. */
struct nk_context *EdGL_Init(void) {
    nk_init_default(&te_nk, NULL);
    nk_font_atlas_init_default(&te_atlas);
    return &te_nk;
}

struct nk_font_atlas *EdGL_FontBegin(void) {
    nk_font_atlas_clear(&te_atlas);
    nk_font_atlas_init_default(&te_atlas);
    nk_font_atlas_begin(&te_atlas);
    return &te_atlas;
}

void EdGL_FontDone(void) {
    int w, h;
    struct nk_draw_null_texture null;
    nk_font_atlas_bake(&te_atlas, &w, &h, NK_FONT_ATLAS_ALPHA8);
    nk_font_atlas_end(&te_atlas, nk_handle_id(0), &null);
}

void EdGL_Render(void) {
    struct nk_command const *cmd;
    te.num_texts = te.num_squares = te.num_outlines = te.num_images = te.num_tris = 0;
    te.fills = te.strokes = te.circles = 0;
    nk_foreach(cmd, &te_nk) {
        /* A full list fails the test: a dropped image's icon test failed with nothing said why. */
        if (cmd->type == NK_COMMAND_IMAGE && te.num_images == TE_MAX_IMAGES) T_ASSERT(te.num_images < TE_MAX_IMAGES);
        if (cmd->type == NK_COMMAND_IMAGE && te.num_images < TE_MAX_IMAGES) {
            struct nk_command_image const *im = (struct nk_command_image const *)cmd;
            te.images[te.num_images].id = im->img.handle.id, te.images[te.num_images].alpha = im->col.a;
            te.images[te.num_images].lift = Ed_IconLift(im->img.handle.id);
            memcpy(te.images[te.num_images].region, im->img.region, sizeof(im->img.region));
            te.images[te.num_images++].rect = nk_rect(im->x, im->y, im->w, im->h);
        }
        if (cmd->type == NK_COMMAND_TEXT && te.num_texts < TE_MAX_TEXTS) {
            struct nk_command_text const *t = (struct nk_command_text const *)cmd;
            teText_t *out = &te.texts[te.num_texts++];
            snprintf(out->text, sizeof(out->text), "%.*s", t->length, t->string);
            out->rect = nk_rect(t->x, t->y, t->w, t->h), out->color = t->foreground;
        } else if (cmd->type == NK_COMMAND_RECT_FILLED && te.num_squares < TE_MAX_SQUARES) {
            struct nk_command_rect_filled const *r = (struct nk_command_rect_filled const *)cmd;
            if (r->w != r->h) continue;
            te.square_colors[te.num_squares] = r->color;
            te.squares[te.num_squares++] = nk_rect(r->x, r->y, r->w, r->h);
        } else if (cmd->type == NK_COMMAND_RECT && te.num_outlines < TE_MAX_OUTLINES) {
            struct nk_command_rect const *r = (struct nk_command_rect const *)cmd;
            if (r->w == r->h) te.outlines[te.num_outlines++] = nk_rect(r->x, r->y, r->w, r->h);
        } else if (cmd->type == NK_COMMAND_POLYGON_FILLED) te.fills++;
        else if (cmd->type == NK_COMMAND_CIRCLE_FILLED) te.circles++;
        else if (cmd->type == NK_COMMAND_POLYGON) te.strokes++;
        else if (cmd->type == NK_COMMAND_TRIANGLE_FILLED && te.num_tris < TE_MAX_TRIS) {
            struct nk_command_triangle_filled const *t = (struct nk_command_triangle_filled const *)cmd;
            te.tris[te.num_tris++] = nk_vec2((t->a.x + t->b.x + t->c.x) / 3.0f, (t->a.y + t->b.y + t->c.y) / 3.0f);
        }
    }
    nk_clear(&te_nk);
}

void EdGL_Shutdown(void) {
    nk_font_atlas_clear(&te_atlas);
    nk_free(&te_nk);
}

/* ed_gl.c's EdGL_Scale: the desktop's scale the test sets (te.desktop), 1 when it sets none. */
float EdGL_Scale(void) { return te.desktop > 0 ? te.desktop : 1.0f; }

/* ed_gl.c's EdGL_Density: the drawable's pixels per window pixel the test sets (te.density), 1 when it sets none. */
float EdGL_Density(void) { return te.density > 0 ? te.density : 1.0f; }
