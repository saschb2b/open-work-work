/* A lightning bolt's strip on a real driver (#3165): as wide to each side as it says, joined at its bend, a point at
 * both ends, and one pass of its texture from the first point to the last. Nothing else builds the particle program's
 * path for vertices that stand where they are drawn. */
#define RIBBON_VIEW 64 // pixels; the square viewport, which shows -1..1 on both axes

static color32_t ribbon_pixel(float x, float y) {
    color32_t pixel;
    glReadPixels((int)((x + 1) * RIBBON_VIEW / 2), (int)((y + 1) * RIBBON_VIEW / 2), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
    return pixel;
}

TEST(renderer_shadow_pixels, a_ribbon_is_a_joined_strip_with_one_pass_of_its_texture) {
    viewDef_t const saved = tr.viewDef;
    sceneLight_t const scene = tr.scene;
    texture_t *old_white = (texture_t *)tr.texture[TEX_WHITE];
    static vec3_t const points[] = { { -0.9f, -0.4f, 0 }, { -0.3f, 0, 0 }, { 0.3f, 0, 0 }, { 0.9f, -0.4f, 0 } };
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    texture_t *texture = R_AllocateTexture(2, 1), *white = R_AllocateTexture(1, 1); /* white: all of it in sight */
    R_LoadTextureMipLevel(white, &(texMip_t){ &(color32_t){ 255, 255, 255, 255 }, 1, 1, 0, PIXEL_RGBA });
    color32_t const halves[2] = { { 255, 0, 0, 255 }, { 0, 255, 0, 255 } };
    R_LoadTextureMipLevel(texture, &(texMip_t){ halves, 2, 1, 0, PIXEL_RGBA });
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    tr.texture[TEX_WHITE] = white;
    R_InitParticles();
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOWORLDMODEL };
    Matrix4_identity(&tr.viewDef.viewProjectionMatrix);
    Matrix4_identity(&tr.viewDef.textureMatrix);
    tr.scene.eye = (vec3_t){ 0, 0, 100 };
    glViewport(0, 0, RIBBON_VIEW, RIBBON_VIEW); glDisable(GL_DEPTH_TEST);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    R_DrawRibbon(&(ribbonDraw_t){ .texture = texture, .points = points, .point_count = 4, .half_width = 0.2f,
        .color = { 255, 255, 255, 255 }, .blend_mode = BLEND_MODE_ADD });
    T_EQ(glGetError(), GL_NO_ERROR);
    T_EQ(ribbon_pixel(-0.15f, 0.15f).r, 255); T_EQ(ribbon_pixel(-0.15f, -0.15f).r, 255); /* 0.2 to each side */
    T_EQ(ribbon_pixel(-0.15f, 0.25f).r, 0); T_EQ(ribbon_pixel(-0.15f, -0.25f).r, 0);
    T_EQ(ribbon_pixel(-0.15f, 0).g, 0);
    T_EQ(ribbon_pixel(0.15f, 0).g, 255); T_EQ(ribbon_pixel(0.15f, 0).r, 0); /* the second half of the texture */
    T_EQ(ribbon_pixel(-0.31f, 0.14f).r, 255); T_EQ(ribbon_pixel(-0.28f, 0.14f).r, 255); /* no gap outside the bend */
    glClear(GL_COLOR_BUFFER_BIT);
    R_DrawRibbon(&(ribbonDraw_t){ .texture = texture, .points = points, .point_count = 4, .half_width = 0.2f,
        .color = { 100, 100, 100, 255 }, .blend_mode = BLEND_MODE_ADD });
    for (float y = -0.15f; y < 0.16f; y += 0.05f) /* nothing inside it is drawn twice, which would give 200 */
        T_ASSERT(abs(ribbon_pixel(-0.25f, y).r - 100) <= 1);
    T_EQ(ribbon_pixel(-0.85f, -0.22f).r, 0); /* the end is a point */
    R_ShutdownParticles();
    R_ReleaseTexture(texture); R_ReleaseTexture(white);
    tr.texture[TEX_WHITE] = old_white;
    tr.viewDef = saved, tr.scene = scene;
    pixels_close(window);
}
