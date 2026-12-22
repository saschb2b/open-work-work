/* test_decal_pixels.inc — ground pictures in another player's colour (renderDecal_t.recolor, renderer/r_marks.c) as a
 * real driver draws them. Included from test_renderer_shadow_pixels.c. */

#define DPX_BACK { 128, 0, 128, 255 } /* the ground before them */

/* The area an ally's armed spell would reach, in the ally's colour. Its picture has a glow in the colour of the
 * caster's race, blue for a human one, and white lines: multiplied with the ally's a yellow player's was green, a pink
 * one's blue, and a brown one's not to be seen. Four areas with that picture lie side by side, a pixel each: a yellow
 * ally's, before the own rings' program was ever used; the viewer's own, which stays as the picture is; a brown ally's;
 * and one whose player rested until it faded. The rows are the glow, a line, a black edge and the empty rest. */
TEST(renderer_shadow_pixels, a_recolored_decal_has_the_players_colour_and_lighter_lines) {
    static struct { color32_t texel, want[4]; } const cases[] = {
        { { 73, 170, 255, 255 }, { { 255, 252, 37, 255 }, { 73, 170, 255, 255 }, { 121, 94, 65, 255 }, DPX_BACK } },
        { { 255, 255, 255, 255 }, { { 255, 253, 128, 255 }, { 255, 255, 255, 255 }, { 228, 222, 217, 255 }, DPX_BACK } },
        { { 0, 0, 0, 255 }, { { 0, 0, 0, 255 }, { 0, 0, 0, 255 }, { 0, 0, 0, 255 }, DPX_BACK } },
        { { 73, 170, 255, 0 }, { DPX_BACK, DPX_BACK, DPX_BACK, DPX_BACK } },
    };
    renderDecal_t decals[] = {
        { .color = { 255, 252, 0, 255 }, .recolor = true },
        { .color = { 255, 255, 255, 255 } },
        { .color = { 78, 42, 4, 255 }, .recolor = true },
        { .color = { 255, 252, 0, 0 }, .recolor = true },
    };
    viewDef_t const saved = tr.viewDef;
    war3mapVertex_t corners[9] = { 0 };
    war3map_t map = { .width = 3, .height = 3, .vertices = corners };
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    tr.buffer[RBUF_TEMP1] = R_MakeVertexArrayObject(NULL, 0);
    FOR_LOOP(i, 9) corners[i] = (war3mapVertex_t){ .accurate_height = 8192, .level = 2 };
    tr.world = &map;
    texture_t *texture = R_AllocateTexture(1, 1);
    FOR_LOOP(i, 4) decals[i].origin = (vec2_t){ 32 + 64 * i, 32 }, decals[i].texture = texture, decals[i].radius = 30;
    tr.viewDef = (viewDef_t){ .decals = decals, .num_decals = 4, .rdflags = RDF_NOFRUSTUMCULL };
    Matrix4_ortho(&tr.viewDef.viewProjectionMatrix, 0, 256, 0, 64, -1000, 1000);
    glViewport(0, 0, 4, 1); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        color32_t texel = cases[i].texel, pixels[4];
        R_LoadTextureMipLevel(texture, &(texMip_t){ &texel, 1, 1, 0, PIXEL_RGBA });
        glClearColor(128 / 255.0f, 0, 128 / 255.0f, 1); glClear(GL_COLOR_BUFFER_BIT);
        R_DrawDecals();
        glReadPixels(0, 0, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        T_EQ(glGetError(), GL_NO_ERROR);
        FOR_LOOP(j, 4) {
            color32_t const got = pixels[j], want = cases[i].want[j];
            T_ASSERT(abs(got.r - want.r) <= 1); T_ASSERT(abs(got.g - want.g) <= 1); T_ASSERT(abs(got.b - want.b) <= 1);
        }
    }
    R_InvalidateSplatGeometryCache();
    R_ReleaseTexture(texture);
    R_ShutdownMarks();
    R_DeleteShader(&tr.shader_splat.prog);
    memset(&tr.shader_splat, 0, sizeof(tr.shader_splat));
    R_ReleaseVertexArrayObject(tr.buffer[RBUF_TEMP1]); tr.buffer[RBUF_TEMP1] = NULL;
    tr.world = NULL, tr.viewDef = saved;
    pixels_close(window);
}
#undef DPX_BACK
