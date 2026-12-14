/*
 * ed_font.c - the editor's font, baked texel for device pixel (docs/editor/ui-scale.md). The layout is in editor
 * pixels and the drawable has Ed_DevicePixels of them per editor pixel: the UI scale times what the system gives (two
 * on a Retina screen, where the drawable is twice the window). The glyphs were baked at ED_FONT_SIZE times the UI
 * scale alone, so a Retina screen stretched a 13-pixel atlas over 26 pixels, soft; and the atlas was never baked
 * again when the window moved to a screen of another density. Glyph quads also landed between device pixels (the
 * baker's y0 keeps the ascent's fraction, the layout's places are fractional at 125% or 150%), sampled with
 * GL_LINEAR: soft text even at 100%. Ed_SnapVerts puts them on whole device pixels.
 */
#include "ed_font.h"
#include <math.h>

#define ED_FONT_RETOL 0.01f // device pixels per editor pixel; a drawable rounded to whole pixels at a fractional
                            // density moves the ratio by less than this, a screen of another density by far more

/* The characters the European editions' World Editor strings use, all in NotoSans: Latin with its accents (Polish,
 * Czech), Greek, Cyrillic (Russian) and general punctuation. And the carriage return, NotoSans' empty glyph: the
 * script window shows war3map.j as its bytes are, and World Editor ends many of its lines with CR LF; without it the
 * font's fallback drew a '?' at the end of each. */
static nk_rune const ed_glyphs[] = { 0x000D, 0x000D, 0x0020, 0x024F, 0x0370, 0x03FF, 0x0400, 0x052F, 0x2000, 0x206F,
                                     0 };

/* The baked size (device pixels) and the ratio it was baked for; 0 before the first bake. */
static struct {
    float px, ratio;
} edf;

float Ed_DevicePixels(void) { return ed.scale * EdGL_Density(); }
float Ed_FontPixels(void) { return edf.px; }

/* NotoSans from the engine's share/fonts, as the launcher uses; Nuklear's own font, logged, when it is missing.
 * pixel_snap stays 0: rounding each advance to a whole pixel made words uneven at 150% ("Mi ne", "L ocation"); the
 * pen keeps its fraction and Ed_SnapVerts puts each glyph on the device pixel nearest to it. */
static struct nk_font *Ed_FontAdd(struct nk_font_atlas *atlas, float px) {
    void *ttf;
    struct nk_font_config cfg = nk_font_config(px);
    int const size = ed.ei.FS_ReadFile("fonts/NotoSans-Regular.ttf", &ttf);
    cfg.range = ed_glyphs;
    struct nk_font *font = size > 0 ? nk_font_atlas_add_from_memory(atlas, ttf, (nk_size)size, px, &cfg) : NULL;
    if (size > 0) ed.ei.FS_FreeFile(ttf);
    if (!font) fprintf(stderr, "editor: fonts/NotoSans-Regular.ttf does not load; Nuklear's own font instead\n");
    return font ? font : nk_font_atlas_add_default(atlas, px, NULL);
}

void Ed_FontFrame(void) {
    float const ratio = Ed_DevicePixels();
    if (edf.px > 0 && fabsf(ratio - edf.ratio) < ED_FONT_RETOL) return;
    if (edf.px > 0) fprintf(stderr, "editor: font baked again for %g device pixels per editor pixel\n", ratio);
    struct nk_font *font = Ed_FontAdd(EdGL_FontBegin(), ED_FONT_SIZE * ratio);
    EdGL_FontDone();
    font->handle.height = ED_FONT_SIZE; /* after the bake, which sets the baked height; glyphs scale by the ratio */
    nk_style_set_font(ed.nk, &font->handle);
    edf.px = ED_FONT_SIZE * ratio, edf.ratio = ratio;
}

void Ed_FontInit(void) { edf.px = edf.ratio = 0, Ed_FontFrame(); }

void Ed_SnapVerts(void *verts, size_t count, size_t stride, struct nk_vec2 null_uv, float ratio) {
    FOR_LOOP(i, count) {
        float *v = (float *)((uint8_t *)verts + i * stride);
        if (v[2] == null_uv.x && v[3] == null_uv.y) continue;
        v[0] = roundf(v[0] * ratio) / ratio, v[1] = roundf(v[1] * ratio) / ratio;
    }
}
