/* A selection ring fades into the distance fog with the ground it lies on, as in 1.29.2 (#3131,
 * tools/parity/probes/input-fog-things.j). The splat program knew no fog and drew it at full strength. */
TEST(renderer_shadow_pixels, a_ring_fades_into_the_distance_fog) {
    static struct { bool fog; float end; color32_t want; } const cases[] = {
        { false, 2, { 0, 255, 0, 255 } },
        { true, 2, { 102, 128, 102, 255 } }, /* clip w is 1, so the quad lies halfway into a fog that ends at 2 */
        { true, 0.5f, { 204, 0, 204, 255 } },
    };
    vec2_t const mins = { -1, -1 }, maxs = { 1, 1 };
    viewDef_t const saved = tr.viewDef;
    color32_t pixel;
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    tr.buffer[RBUF_TEMP1] = R_MakeVertexArrayObject(NULL, 0);
    texture_t *texture = R_AllocateTexture(1, 1);
    R_LoadTextureMipLevel(texture, &(texMip_t){ &(color32_t){ 255, 255, 255, 255 }, 1, 1, 0, PIXEL_RGBA });
    Matrix4_identity(&tr.viewDef.viewProjectionMatrix);
    glViewport(0, 0, 4, 4); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        spriteState_t *state = &R_SpriteShader(SHADER_SPLAT)->state;
        state->fogEnable = cases[i].fog;
        state->fogColor = (vec3_t){ 0.8f, 0, 0.8f };
        state->fogParams = (vec4_t){ 0, cases[i].end, 0, FOG_LINEAR };
        glClearColor(0, 0, 1, 1); glClear(GL_COLOR_BUFFER_BIT);
        R_RenderFlatRectSplat(&mins, &maxs, 0, texture, R_SPLAT_SHADER(&tr.shader_splat), (color32_t){ 0, 255, 0, 255 });
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
        T_EQ(glGetError(), GL_NO_ERROR);
        T_ASSERT(abs(pixel.r - cases[i].want.r) <= 1); T_ASSERT(abs(pixel.g - cases[i].want.g) <= 1);
        T_ASSERT(abs(pixel.b - cases[i].want.b) <= 1);
    }
    R_ReleaseTexture(texture);
    R_DeleteShader(&tr.shader_splat.prog);
    memset(&tr.shader_splat, 0, sizeof(tr.shader_splat));
    R_ReleaseVertexArrayObject(tr.buffer[RBUF_TEMP1]); tr.buffer[RBUF_TEMP1] = NULL;
    tr.viewDef = saved;
    pixels_close(window);
}

/* A particle that takes the fog fades halfway with the ground, and one that does not keeps its colour. This also builds
 * the program on a real driver, which no other test does. */
TEST(renderer_shadow_pixels, a_particle_fades_only_when_it_takes_the_fog) {
    viewDef_t const saved = tr.viewDef;
    texture_t *old_white = (texture_t *)tr.texture[TEX_WHITE];
    color32_t pixel;
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    texture_t *texture = R_AllocateTexture(1, 1);
    R_LoadTextureMipLevel(texture, &(texMip_t){ &(color32_t){ 255, 255, 255, 255 }, 1, 1, 0, PIXEL_RGBA });
    tr.texture[TEX_WHITE] = texture;
    R_InitParticles();
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOWORLDMODEL, .fogEnable = true, .fogEnd = 2, .fogColor = { 0.8f, 0, 0.8f } };
    Matrix4_identity(&tr.viewDef.viewProjectionMatrix);
    Matrix4_identity(&tr.viewDef.textureMatrix);
    glViewport(0, 0, 4, 4); glDisable(GL_DEPTH_TEST);
    FOR_LOOP(fogged, 2) {
        particleScene_t scene = { 0 };
        cparticle_t *previous = R_BeginParticleScene(&scene);
        glClearColor(0, 0, 1, 1); glClear(GL_COLOR_BUFFER_BIT);
        cparticle_t *p = R_SpawnParticle();
        p->texture = texture;
        p->org = p->vel = p->accel = (vec3_t){ 0 };
        FOR_LOOP(i, 3) p->color[i] = (color32_t){ 0, 255, 0, 255 }, p->size[i] = 4;
        p->time = 0; p->lifespan = 1; p->midtime = 128; p->columns = p->rows = 1;
        p->blend_mode = BLEND_MODE_BLEND;
        p->fogged = fogged;
        R_DrawParticles();
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
        T_EQ(glGetError(), GL_NO_ERROR);
        T_ASSERT(abs(pixel.r - (fogged ? 102 : 0)) <= 1); T_ASSERT(abs(pixel.g - (fogged ? 128 : 255)) <= 1);
        T_ASSERT(abs(pixel.b - (fogged ? 102 : 0)) <= 1);
        R_EndParticleScene(&scene, previous);
        R_ClearParticleScene(&scene);
    }
    R_ShutdownParticles();
    R_ReleaseTexture(texture);
    tr.texture[TEX_WHITE] = old_white;
    tr.viewDef = saved;
    pixels_close(window);
}
