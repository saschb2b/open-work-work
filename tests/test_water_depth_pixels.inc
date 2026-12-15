/* A Forcewall spans the water surface. The next transparent draw must still see the bed's depth (#1943). */
void _W3M_DrawAlphaSurfaces(void);

TEST(renderer_shadow_pixels, water_preserves_bed_depth_for_particles) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    buffer_t *quad = pixels_quad();
    maplayer_t water = { .type = MAPLAYERTYPE_WATER, .buffer = quad, .num_vertices = 6 };
    mapsegment_t segment = { .layers = &water };
    texture_t white = { .texid = pixels_texture() };
    color32_t pixel = COLOR32_WHITE;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
    tr.texture[TEX_WHITE] = &white;
    g_mapSegments = &segment;
    R_LoadShader(&sd_default, NULL, &tr.shader_default);
    Matrix4_identity(&tr.shader_default.state.viewProjection);
    Matrix4_identity(&tr.shader_default.state.model);
    glViewport(0, 0, 8, 8);
    Frustum_Calculate(&tr.shader_default.state.viewProjection, &tr.viewDef.frustum);
    FOR_LOOP(i, 2) {
        float depth = 0;
        tr.viewDef.waterBaseColor = (vec4_t){1,1,1,i * 0.5f};
        glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);
        _W3M_DrawAlphaSurfaces();
        glReadPixels(4, 4, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
        T_EQ(glGetError(), GL_NO_ERROR);
        T_FEQ(depth, 1.0f, 0.001f);
        glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
        T_ASSERT(i ? pixel.r > 0 : pixel.r == 0);
    }
    g_mapSegments = NULL;
    tr.texture[TEX_WHITE] = NULL;
    tr.viewDef.waterBaseColor = (vec4_t){0};
    tr.viewDef.frustum = (frustum3_t){0};
    R_DeleteShader(&tr.shader_default.prog);
    R_ReleaseVertexArrayObject(quad);
    glDeleteTextures(1, &white.texid);
    pixels_close(window);
}
