/* The shadow grid on lit ground against 1.29.2's colours and places (#3188): input-shadow-strength.j at noon and
 * midnight, and the stripes of shadow-strength.py --stripes. */
#define SHADE_PX 8 // pixels a cell
#define SHADE_CELLS 32 // two pieces of 16
TEST(renderer_shadow_pixels, ground_shade_has_retails_colour_and_pieces) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    static struct { vec3_t light; color32_t clear, dark; } const hours[] = {
        { { 0.961f, 0.961f, 0.988f }, { 140, 97, 53 }, { 76, 54, 38 } },  /* 12:00 */
        { { 0.318f, 0.529f, 0.804f }, { 46, 54, 43 }, { 25, 30, 31 } }, /* 0:00 */
    };
    uint8_t cells[SHADE_CELLS * SHADE_CELLS] = {0}, image[SHADE_PX * SHADE_CELLS][4];
    war3map_t map = { .width = 9, .height = 9 };
    buffer_t *quad = pixels_quad();
    GLuint fbo, target;
    R_InvalidateTextureBindingCache(); /* another context's */
    R_InitTextureFormats();
    tr.world = &map;
    tr.render_phase = RENDER_PHASE_SOLID;
    FOR_LOOP(y, SHADE_CELLS) FOR_LOOP(x, SHADE_CELLS) cells[y * SHADE_CELLS + x] = x == 4 || x >= 16;
    R_ShadeBaked(cells, SHADE_CELLS, SHADE_CELLS);
    texture_t *ground = R_AllocateTexture(1, 1), *seen = R_AllocateTexture(1, 1);
    R_LoadTextureMipLevel(seen, &(texMip_t){ &COLOR32_WHITE, 1, 1, 0, PIXEL_RGBA });
    glGenTextures(1, &target); glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SHADE_PX * SHADE_CELLS, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    glViewport(0, 0, SHADE_PX * SHADE_CELLS, 4); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    R_InvalidateTextureBindingCache(); /* bound past it above */
    R_LoadShader(&sd_default, NULL, &tr.shader_default);
    defaultState_t *state = &tr.shader_default.state;
    Matrix4_identity(&state->viewProjection); Matrix4_identity(&state->model);
    /* The quad spans -1 to 1, the grid 0 to 1. */
    Matrix4_identity(&state->textureMatrix);
    state->textureMatrix.v[0] = state->textureMatrix.v[5] = state->textureMatrix.v[12] = state->textureMatrix.v[13] = 0.5f;
    state->normalMatrix = (mat3_t){ .v = { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
    state->baseColor = (vec4_t){ 1, 1, 1, 1 };
    state->shadowmap = 1, state->fogOfWar = 2;
    FOR_LOOP(i, 2) {
        vec3_t const l = hours[i].light;
        color32_t const want = hours[i].clear, dark = hours[i].dark;
        color32_t const texel = { (uint8_t)(want.r / l.x + 0.5f), (uint8_t)(want.g / l.y + 0.5f), (uint8_t)(want.b / l.z + 0.5f), 255 };
        R_LoadTextureMipLevel(ground, &(texMip_t){ &texel, 1, 1, 0, PIXEL_RGBA });
        state->lightCount = 1;
        state->lights[0] = (mat4_t){ .v = { 0, 0, 0, 2, 0, 0, -1, 0, 0, 0, 0, 0, l.x, l.y, l.z, 1 } }; /* ambient */
        T_ASSERT(R_ShadeGround(true));
        R_BindTexture(ground, 0);
        R_BindTexture(seen, 2);
        R_ApplyShader(&tr.shader_default);
        R_DrawBuffer(quad, 6);
        R_ShadeGround(false);
        glReadPixels(0, 2, SHADE_PX * SHADE_CELLS, 1, GL_RGBA, GL_UNSIGNED_BYTE, image);
        T_EQ(glGetError(), GL_NO_ERROR);
#define SHADE_AT(cell) image[(int)((cell) * SHADE_PX)]
        uint8_t const *clear = SHADE_AT(10.0f), *full = SHADE_AT(24.0f);
        T_ASSERT(abs(clear[0] - want.r) <= 1 && abs(clear[1] - want.g) <= 1 && abs(clear[2] - want.b) <= 1);
        T_ASSERT(abs(full[0] - dark.r) <= 1 && abs(full[1] - dark.g) <= 1 && abs(full[2] - dark.b) <= 1);
        /* The line on cell 4 has its middle at 4 * 16/15 + a texel's half at the piece's edge: 4.27, not 4.5. */
        float mass = 0, moment = 0;
        for (int x = 2 * SHADE_PX; x < 8 * SHADE_PX; x++) {
            float const share = (float)(clear[1] - image[x][1]);
            mass += share, moment += share * (x + 0.5f) / SHADE_PX;
        }
        T_FEQ(moment / mass, 4 * 16 / 15.0f, 0.04f);
        /* At the seam, the mean of the clear cell 15 and the dark cell 16, on both sides of it. */
        T_ASSERT(abs(SHADE_AT(15.95f)[1] - (want.g + dark.g) / 2) <= 2 && abs(SHADE_AT(16.05f)[1] - (want.g + dark.g) / 2) <= 2);
#undef SHADE_AT
    }
    state->lightCount = 0, state->fogOfWar = 0;
    R_DeleteShader(&tr.shader_default.prog);
    R_ShadeClear();
    R_ReleaseTexture(ground);
    R_ReleaseTexture(seen);
    texture_t *grid = tr.texture[TEX_TERRAIN_SHADOW];
    tr.texture[TEX_TERRAIN_SHADOW] = NULL;
    R_ReleaseTexture(grid);
    R_ReleaseVertexArrayObject(quad);
    tr.world = NULL;
    glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &target);
    pixels_close(window);
}

/* A file's texels come back as they went up, the bound framebuffer staying bound. */
TEST(renderer_shadow_pixels, a_texture_reads_back_as_decoded) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    color32_t texels[6] = { { 5, 0, 0, 255 }, { 0, 0, 0, 35 }, { 255, 1, 2, 0 }, { 9, 8, 7, 6 }, { 0, 0, 0, 0 }, { 1, 2, 3, 4 } }, back[6];
    GLint before = -1, after = -1;
    R_InvalidateTextureBindingCache();
    R_InitTextureFormats();
    texture_t *texture = R_AllocateTexture(3, 2);
    R_LoadTextureMipLevel(texture, &(texMip_t){ texels, 3, 2, 0, PIXEL_BGRA });
    R_SwapRedBlue((uint8_t *)texels, 6, sizeof(color32_t));
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    T_ASSERT(R_ReadTexture(texture, back));
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &after);
    T_EQ(before, after);
    T_ASSERT(!memcmp(texels, back, sizeof(back)));
    color32_t const patch[2] = { { 11, 12, 13, 14 }, { 15, 16, 17, 18 } };
    R_UpdateTextureRect(texture, 2, 0, &(texMip_t){ patch, 1, 2, 0, PIXEL_RGBA });
    texels[2] = patch[0], texels[5] = patch[1];
    T_ASSERT(R_ReadTexture(texture, back) && !memcmp(texels, back, sizeof(back)));
    T_EQ(glGetError(), GL_NO_ERROR);
    R_ReleaseTexture(texture);
    pixels_close(window);
}
