#include "test.h"
#include "renderer/r_local.h"

refImport_t ri;
struct render_globals tr;
static rect_t font_test_scene;
static bool font_test_enabled;

static cstring_t font_test_cvar(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "r_font_lowres_sharp")) return font_test_enabled ? "1" : "0";
    return fallback;
}

rect_t R_UISceneRect(void) { return font_test_scene; }

/* GL entry points the font code links against; measuring text (R_GetTextSize) never reaches them. */
void R_ReleaseTexture(texture_t *texture) { (void)texture; }
texture_t *R_AllocateTexture(uint32_t width, uint32_t height) { (void)width, (void)height; return NULL; }
void R_LoadTextureMipLevel(texture_t *texture, texMip_t const *mip) { (void)texture, (void)mip; }
vertex_t *R_AddQuad(vertex_t *buffer, rect_t const *screen, rect_t const *uv, color32_t color, float z) {
    (void)screen, (void)uv, (void)color, (void)z;
    return buffer;
}
void R_DrawImageEx(drawImage_t const *drawImage) { (void)drawImage; }
void R_DrawImageBatch(texture_t const *texture, SHADERTYPE shaderType, BLEND_MODE alphamode, float uActiveGlow,
                      float uRadialShade, bool hasClip, rect_t const *clip, vertex_t const *vertices,
                      uint32_t num_vertices, bool repeat) {
    (void)texture, (void)shaderType, (void)alphamode, (void)uActiveGlow, (void)uRadialShade, (void)hasClip;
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
