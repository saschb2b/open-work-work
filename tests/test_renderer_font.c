#include "test.h"
#include "renderer/r_local.h"

refImport_t ri;
struct render_globals tr;
rect_t font_test_scene; /* test_renderer_font_spacing.c sets it with tr.drawableSize to lay text out on a screen */
static bool font_test_enabled;

static cstring_t font_test_cvar(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "r_font_lowres_sharp")) return font_test_enabled ? "1" : "0";
    return fallback;
}

rect_t R_UISceneRect(void) { return font_test_scene; }

/* Shared with test_renderer_font_wrap.c, which draws text in a TrueType font built in memory. */
rect_t font_test_quads[64];
color32_t font_test_quad_colors[64]; /* each recorded glyph's colour, for test_renderer_font_colour_codes.c */
uint32_t font_test_quad_count;
size2_t font_test_texels[64]; /* each recorded glyph's bitmap in glyph page texels, for test_renderer_font_raster.c */

/* A glyph page of a real TrueType font: one stand-in sized as asked, so such text can be drawn, not only measured. */
static texture_t font_test_page;

/* GL entry points the font code links against; R_AddQuad records each emitted glyph rect. */
void R_ReleaseTexture(texture_t *texture) { (void)texture; }
texture_t *R_AllocateTexture(uint32_t width, uint32_t height) {
    font_test_page.width = width, font_test_page.height = height;
    return &font_test_page;
}
void R_LoadTextureMipLevel(texture_t *texture, texMip_t const *mip) { (void)texture, (void)mip; }
vertex_t *R_AddQuad(vertex_t *buffer, rect_t const *screen, rect_t const *uv, color32_t color, float z) {
    (void)z;
    if (!screen || font_test_quad_count >= sizeof(font_test_quads) / sizeof(*font_test_quads)) return buffer;
    font_test_texels[font_test_quad_count] = (size2_t){ (uint32_t)roundf(uv->w * font_test_page.width),
                                                        (uint32_t)roundf(uv->h * font_test_page.height) };
    font_test_quad_colors[font_test_quad_count] = color, font_test_quads[font_test_quad_count++] = *screen;
    return buffer;
}
void R_DrawImageEx(drawImage_t const *drawImage) { (void)drawImage; }
void R_DrawImageBatch(texture_t const *texture, SHADERTYPE shaderType, BLEND_MODE alphamode,
                      float uRadialShade, bool hasClip, rect_t const *clip, vertex_t const *vertices,
                      uint32_t num_vertices, bool repeat) {
    (void)texture, (void)shaderType, (void)alphamode, (void)uRadialShade, (void)hasClip;
    (void)clip, (void)vertices, (void)num_vertices, (void)repeat;
}

/* Include production helpers so the test exercises the renderer's thresholds
 * and coordinate conversion without requiring a GL context or font asset. */
#include "renderer/r_font.c"

TEST(renderer_font, low_resolution_anchor_snapping_uses_drawable_pixel_scale) {
    size2_t saved_size = tr.drawableSize;
    rect_t saved_scene = font_test_scene;
    cstring_t (*saved_cvar)(cstring_t, cstring_t) = ri.CvarString;
    vec2_t snapped;

    ri.CvarString = font_test_cvar;
    font_test_enabled = true;
    tr.drawableSize = (size2_t){640, 480};
    T_ASSERT(R_LowResSharpFonts());
    font_test_scene = (rect_t){100.0f, 50.0f, 400.0f, 300.0f};
    snapped = R_SnapTextAnchor((vec2_t){111.4f, 64.4f});
    T_FEQ(snapped.x, 111.25f, 0.0001f);
    T_FEQ(snapped.y, 64.375f, 0.0001f);

    font_test_enabled = false;
    T_ASSERT(!R_LowResSharpFonts());
    font_test_enabled = true;
    tr.drawableSize = (size2_t){1024, 768};
    T_ASSERT(!R_LowResSharpFonts());
    tr.drawableSize = (size2_t){640, 700};
    T_ASSERT(!R_LowResSharpFonts());

    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
    ri.CvarString = saved_cvar;
}

TEST(renderer_font, authored_line_advance_sets_every_line_height) {
    font_t font = { .size = 15.0f, .height = 20 };
    drawText_t text = { .font = &font, .text = "\n\n", .lineHeight = 1.33f };
    float const own = R_GetTextSize(&text).y;

    /* Three lines step and measure one authored advance each (retail's message frames: one font height). */
    text.lineAdvance = 0.017f;
    T_FEQ(R_GetTextSize(&text).y, 3 * 0.017f, 0.00001f);
    /* Without one the font's own height times lineHeight stays. */
    text.lineAdvance = 0.0f;
    T_FEQ(R_GetTextSize(&text).y, own, 0.00001f);
    T_FEQ(own, 2 * R_GetFontHeight(&font) * 1.33f + R_GetFontHeight(&font), 0.00001f);
}

TEST(renderer_font, glyph_atlas_side_scales_directly_to_power_of_two) {
    T_EQ(R_GlyphAtlasSide(8.0f), 128);
    T_EQ(R_GlyphAtlasSide(18.0f), 256);
    T_EQ(R_GlyphAtlasSide(32.0f), 512);
    T_EQ(R_GlyphAtlasSide(64.0f), 1024);
    T_EQ(R_GlyphAtlasSide(102.0f), 2048);
    T_EQ(R_GlyphAtlasSide(400.0f), 4096);
}

static void init_synthetic_font(font_t *font, glyphSet_t *set, texture_t *tex, int height) {
    memset(font, 0, sizeof(*font));
    memset(set, 0, sizeof(*set));
    memset(tex, 0, sizeof(*tex));
    tex->width = tex->height = 128;
    set->image = tex;
    /* Each printable ASCII glyph advances 0.010 UI units (20 / (FONT_SCALE * UI_FONT_COORD_SCALE)). */
    for (int i = 32; i < 127; i++) {
        set->glyphs[i].x0 = 0; set->glyphs[i].y0 = 0;
        set->glyphs[i].x1 = 16; set->glyphs[i].y1 = 16;
        set->glyphs[i].xoff = 0.0f; set->glyphs[i].yoff = 0.0f;
        set->glyphs[i].xadvance = 20.0f;
    }
    font->size = 26.0f;
    font->height = height;
    /* Page 0 of plane 0 holds U+0000..U+00FF; the plane is static, as the callers' fonts are on their stacks. */
    static glyphSet_t *plane0[PLANE_GLYPHSETS];
    memset(plane0, 0, sizeof(plane0));
    plane0[0] = set;
    font->planes[0] = plane0;
}

TEST(renderer_font, multiline_horizontal_justification_aligns_each_line_individually) {
    font_t font;
    glyphSet_t set;
    texture_t tex;
    size2_t saved_size = tr.drawableSize;
    drawText_t dt = {
        .font = &font, .rect = { 0.1f, 0.2f, 0.2f, 0.05f },
        .color = COLOR32_WHITE, .lineAdvance = 0.013f, .textWidth = 0.2f,
    };

    tr.drawableSize = (size2_t){ 1920, 1080 };
    init_synthetic_font(&font, &set, &tex, 16);

    /* Longer line first, shorter second: each line centers independently in rect [0.1..0.3]. */
    dt.text = "AAAA|nBB";
    dt.halign = FONT_JUSTIFYCENTER; dt.valign = FONT_JUSTIFYTOP;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 6u);
    T_FEQ(font_test_quads[0].x, 0.180f, 0.0001f); /* AAAA: width 0.040 -> 0.1 + (0.2 - 0.04)/2 */
    T_FEQ(font_test_quads[4].x, 0.190f, 0.0001f); /* BB:   width 0.020 -> 0.1 + (0.2 - 0.02)/2 */

    /* Shorter line first with colour codes: codes take zero width and both lines center independently. */
    dt.text = "|cffff0000BB|r\n|cffffffffAAAA|r";
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 6u);
    T_FEQ(font_test_quads[0].x, 0.190f, 0.0001f);
    T_FEQ(font_test_quads[2].x, 0.180f, 0.0001f);

    /* Right-justified multi-line text flushes every line to rect.x + rect.w = 0.300. */
    dt.text = "AAAA|nBB";
    dt.halign = FONT_JUSTIFYRIGHT;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 6u);
    T_FEQ(font_test_quads[0].x, 0.260f, 0.0001f);
    T_FEQ(font_test_quads[4].x, 0.280f, 0.0001f);

    /* Left-justified multi-line text keeps every line at rect.x = 0.100. */
    dt.halign = FONT_JUSTIFYLEFT;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 6u);
    T_FEQ(font_test_quads[0].x, 0.100f, 0.0001f);
    T_FEQ(font_test_quads[4].x, 0.100f, 0.0001f);

    /* Word-wrapped centered text centers the wrapped second line independently. */
    dt.text = "AAAA BB";
    dt.halign = FONT_JUSTIFYCENTER;
    dt.flags = DRAW_WORD_WRAP;
    dt.textWidth = 0.050f;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 7u);
    T_FEQ(font_test_quads[0].x, 0.175f, 0.0001f); /* "AAAA " width 0.050 -> 0.1 + (0.2 - 0.05)/2 */
    T_FEQ(font_test_quads[5].x, 0.190f, 0.0001f); /* "BB"    width 0.020 -> 0.1 + (0.2 - 0.02)/2 */

    tr.drawableSize = saved_size;
}

/* Lines in the middle of a box: each has its baseline 0.3 em below its own middle in a font with four fifths of its
 * height above the baseline, as 1.29.2 centres a box one em tall (#2987; test_renderer_font_middle_line.c has the whole
 * pixels). The glyphs' quads start at the baseline here. The font's whole line box was centred, 0.016 of it. */
TEST(renderer_font, middle_valign_centers_an_em_a_line_without_top_clamp) {
    font_t font;
    glyphSet_t set;
    texture_t tex;
    size2_t saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    drawText_t dt = {
        .font = &font, .rect = { 0.1f, 0.1f, 0.2f, 0.035f },
        .color = COLOR32_WHITE, .lineAdvance = 0.013f, .textWidth = 0.2f,
        .halign = FONT_JUSTIFYCENTER, .valign = FONT_JUSTIFYMIDDLE,
    };

    tr.drawableSize = (size2_t){ 1920, 1080 };
    font_test_scene = (rect_t){ 0 }; /* no screen, so no whole pixels */
    init_synthetic_font(&font, &set, &tex, 16); /* R_GetFontHeight = 0.016 */
    font.above = 0.8f;
    float const base = 0.1175f + 0.3f * INV_SCALE_Y(font.size); /* the box's middle and one line's baseline below it */

    dt.text = "A";
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 1u);
    T_FEQ(font_test_quads[0].y, base, 0.0001f);

    /* 2 lines 0.013 apart, half of that above and below the middle. */
    dt.text = "A|nB";
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 2u);
    T_FEQ(font_test_quads[0].y, base - 0.0065f, 0.0001f);
    T_FEQ(font_test_quads[1].y, base + 0.0065f, 0.0001f);

    /* 3 lines, taller than the box of 0.035: they stay centred instead of clamping to its top at 0.100. */
    dt.text = "A|nB|nC";
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 3u);
    T_FEQ(font_test_quads[0].y, base - 0.013f, 0.0001f);
    T_FEQ(font_test_quads[1].y, base, 0.0001f);
    T_FEQ(font_test_quads[2].y, base + 0.013f, 0.0001f);

    /* Bottom-aligned overflowing text still clamps to rect.y so it does not escape above its box. */
    dt.valign = FONT_JUSTIFYBOTTOM;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 3u);
    T_FEQ(font_test_quads[0].y, 0.100f, 0.0001f);

    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
}
