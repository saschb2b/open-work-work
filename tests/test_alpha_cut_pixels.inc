/* Which texels each filter mode draws and what becomes of them, read off 1.29.2 (#3162, tools/parity/probes/alpha-cuts.py):
 * alpha key from an alpha of 192 on, blended by it; every other mode but None from 4 on, added or blended by it too, where
 * the modulating ones leave it out. The alpha may be the texture's or the layer's, the geoset's or the particle's own.
 * Ours cut alpha key at 128 without a blend, cut nothing else, and added an Additive layer at full strength. */
typedef struct { BLEND_MODE mode; uint8_t color, alpha, ground, want; } alphaCut_t;
static alphaCut_t const alpha_cuts[] = {
    { BLEND_MODE_ALPHAKEY, 255, 192, 0, 192 },
    { BLEND_MODE_ALPHAKEY, 255, 191, 0, 0 },
    { BLEND_MODE_ALPHAKEY, 0, 204, 136, 27 },
    { BLEND_MODE_BLEND, 255, 4, 0, 4 },
    { BLEND_MODE_BLEND, 255, 3, 0, 0 },
    { BLEND_MODE_ADD, 204, 204, 0, 163 },
    { BLEND_MODE_ADD, 255, 4, 0, 4 },
    { BLEND_MODE_ADD, 255, 3, 0, 0 },
    { BLEND_MODE_MODULATE, 0, 4, 136, 0 },
    { BLEND_MODE_MODULATE, 0, 3, 136, 136 },
    { BLEND_MODE_MODULATE, 128, 60, 136, 68 },
    { BLEND_MODE_MODULATE_2X, 0, 4, 136, 0 },
    { BLEND_MODE_MODULATE_2X, 0, 3, 136, 136 },
    { BLEND_MODE_MODULATE_2X, 128, 60, 136, 137 },
};
static alphaCut_t const alpha_cut_layers[] = { /* modes a particle has not, or has another way */
    { BLEND_MODE_NONE, 204, 17, 136, 204 },
    { BLEND_MODE_ADDALPHA, 204, 204, 0, 163 },
    { BLEND_MODE_ADDALPHA, 255, 3, 0, 0 },
};

static texture_t *alpha_cut_texture(alphaCut_t const *cut, bool own) {
    texture_t *texture = R_AllocateTexture(1, 1);
    color32_t const texel = { cut->color, cut->color, cut->color, own ? 255 : cut->alpha };
    R_LoadTextureMipLevel(texture, &(texMip_t){ &texel, 1, 1, 0, PIXEL_RGBA });
    glClearColor(BYTE2FLOAT(cut->ground), BYTE2FLOAT(cut->ground), BYTE2FLOAT(cut->ground), 1);
    glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return texture;
}

static void alpha_cut_check(alphaCut_t const *cut, cstring_t what, bool own) {
    color32_t shown;
    glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &shown);
    T_EQ(glGetError(), GL_NO_ERROR);
    if (abs(shown.g - cut->want) > 1)
        fprintf(stderr, "%s, mode %d, alpha %u (%s): %u, not %u\n", what, cut->mode, cut->alpha, own ? "own" : "texture's", shown.g, cut->want);
    T_ASSERT(abs(shown.g - cut->want) <= 1);
}

TEST(renderer_shadow_pixels, layers_draw_the_alpha_their_mode_takes) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    glViewport(0, 0, 4, 4);
    modelProg_t *shader = calloc(1, sizeof(*shader));
    R_LoadShader(&sd_model, NULL, shader);
    modelState_t *s = &shader->state;
    vertex_t quad[6] = { 0 };
    R_AddQuad(quad, &(rect_t){ -1, -1, 2, 2 }, &(rect_t){ 0, 0, 1, 1 }, COLOR32_WHITE, 0);
    FOR_LOOP(v, 6) quad[v].boneWeight[0] = 255;
    buffer_t *buf = R_MakeVertexArrayObject(quad, 6);
    GLuint const seen = pixels_texture(); /* the fog of war: all visible */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, (uint8_t[]){ 255, 255, 255, 255 });
    tr.render_phase = RENDER_PHASE_SOLID;
    s->boneCount = 1, s->fogOfWar = 2;
    Matrix4_identity(&s->bones[0]); Matrix4_identity(&s->viewProjection); Matrix4_identity(&s->lightMatrix);
    Matrix4_identity(&s->textureMatrix); Matrix4_identity(&s->model);
    s->uvMatrix = s->normalMatrix = (mat3_t){ .v = { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
    uint32_t const both = sizeof(alpha_cuts) / sizeof(*alpha_cuts), only = sizeof(alpha_cut_layers) / sizeof(*alpha_cut_layers);
    FOR_LOOP(i, both + only) FOR_LOOP(own, 2) {
        alphaCut_t const *cut = i < both ? alpha_cuts + i : alpha_cut_layers + (i - both);
        texture_t *texture = alpha_cut_texture(cut, own);
        mdxMaterialLayer_t const layer = { .blendMode = cut->mode, .flags = MODEL_GEO_TWOSIDED };
        T_ASSERT(MDLX_ApplyLayerState(&(mdxLayerState_t){ .shader = shader, .layer = &layer, .unshaded = true }));
        glDisable(GL_DEPTH_TEST);
        s->geosetColor = (vec4_t){ 1, 1, 1, own ? BYTE2FLOAT(cut->alpha) : 1 };
        R_ActiveTexture(GL_TEXTURE2);
        R_BindGLTexture(GL_TEXTURE_2D, seen);
        R_BindTexture(texture, 0);
        R_ApplyShader(shader);
        R_DrawBuffer(buf, 6);
        alpha_cut_check(cut, "layer", own);
        R_ReleaseTexture(texture);
    }
    R_ActiveTexture(GL_TEXTURE2);
    R_BindGLTexture(GL_TEXTURE_2D, 0); /* the next test's context counts its textures from 1 again */
    R_ActiveTexture(GL_TEXTURE0);
    glDeleteTextures(1, &seen);
    R_ReleaseVertexArrayObject(buf);
    R_DeleteShader(&shader->prog);
    free(shader);
    pixels_close(window);
}

TEST(renderer_shadow_pixels, particles_draw_the_alpha_their_mode_takes) {
    viewDef_t const saved = tr.viewDef;
    texture_t *old_white = (texture_t *)tr.texture[TEX_WHITE];
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    texture_t *white = R_AllocateTexture(1, 1);
    R_LoadTextureMipLevel(white, &(texMip_t){ &(color32_t){ 255, 255, 255, 255 }, 1, 1, 0, PIXEL_RGBA });
    tr.texture[TEX_WHITE] = white;
    R_InitParticles();
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOWORLDMODEL };
    Matrix4_identity(&tr.viewDef.viewProjectionMatrix);
    Matrix4_identity(&tr.viewDef.textureMatrix);
    glViewport(0, 0, 4, 4); glDisable(GL_DEPTH_TEST);
    FOR_LOOP(i, sizeof(alpha_cuts) / sizeof(*alpha_cuts)) FOR_LOOP(own, 2) {
        alphaCut_t const *cut = alpha_cuts + i;
        texture_t *texture = alpha_cut_texture(cut, own);
        particleScene_t scene = { 0 };
        cparticle_t *previous = R_BeginParticleScene(&scene), *p = R_SpawnParticle();
        p->texture = texture;
        p->org = p->vel = p->accel = (vec3_t){ 0 };
        FOR_LOOP(k, 3) p->color[k] = (color32_t){ 255, 255, 255, own ? cut->alpha : 255 }, p->size[k] = 4;
        p->time = 0; p->lifespan = 1; p->midtime = 128; p->columns = p->rows = 1;
        p->blend_mode = cut->mode;
        R_DrawParticles();
        alpha_cut_check(cut, "particle", own);
        R_EndParticleScene(&scene, previous);
        R_ClearParticleScene(&scene);
        R_ReleaseTexture(texture);
    }
    R_ShutdownParticles();
    R_ReleaseTexture(white);
    tr.texture[TEX_WHITE] = old_white;
    tr.viewDef = saved;
    pixels_close(window);
}
