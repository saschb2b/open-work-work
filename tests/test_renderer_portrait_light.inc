/* #2890: the light of a HUD portrait (RDF_PORTRAIT), measured in 1.29.2 with tools/parity/probes/portrait-light.j. A model
 * with a light of its own (Lego Wars' Magic Tower) lost the portrait's light to it and drew black but for its flame. */
static modelState_t rmpl_light(mdxModel_t const *mdx, uint32_t rdflags, int mode) {
    struct render_globals const saved = tr;
    renderEntity_t const entity = { .scale = 1.0f, .flags = RF_PORTRAIT_LIGHTING };
    mat4_t transform;
    mdxEntityDraw_t const draw = { .scene = &entity, .entity = &entity, .model = mdx, .transform = &transform };
    modelProg_t shader = { 0 };
    Matrix4_identity(&transform);
    tr.scene.mode = mode;
    tr.viewDef.rdflags = RDF_NOWORLDMODEL | RDF_USE_ENTITY_CAMERA | rdflags;
    /* The hour's light must not reach a portrait: midnight and noon drew the same pixels. */
    tr.viewDef.entityLight = (environLight_t){ .color = { 0.1f, 0.2f, 0.9f }, .intensity = 1.0f, .valid = true };
    MDLX_SetLighting(&shader, &draw);
    tr = saved;
    return shader.state;
}

TEST(renderer_model, portrait_keeps_its_light_beside_a_models_own) {
    mdxLight_t flame = { .type = MODELLIGHTTYPE_OMNI, .AttenuationStart = 80.0f, .AttenuationEnd = 200.0f,
                         .Color = { 1.0f, 0.5f, 0.0f }, .Intensity = 1.0f };
    mdxModel_t const models[] = { { .lights = NULL }, { .lights = &flame } };

    FOR_LOOP(i, 2) {
        modelState_t const state = rmpl_light(&models[i], RDF_PORTRAIT, LIGHTING_CLASSIC);
        mat4_t const *key = &state.lights[0];
        T_EQ(state.lightCount, 1 + i);
        T_FEQ(key->v[3], (float)R_MODEL_LIGHT_DIRECT, 0.001f);
        /* -dir: the way the light travels, fixed in model space whatever the model's camera. */
        T_FEQ(key->v[4], -0.616f, 0.001f);
        T_FEQ(key->v[5], 0.484f, 0.001f);
        T_FEQ(key->v[6], -0.622f, 0.001f);
        FOR_LOOP(c, 3) T_FEQ(key->v[8 + c] * key->v[11], 1.0f, 0.001f);
        FOR_LOOP(c, 3) T_FEQ(key->v[12 + c] * key->v[15], 0.33f, 0.001f);
    }
    T_FEQ(rmpl_light(&models[1], RDF_PORTRAIT, LIGHTING_CLASSIC).lights[1].v[3], (float)R_MODEL_LIGHT_OMNI, 0.001f);
    /* A menu scene is no portrait: its authored lights stay its only ones. */
    T_EQ(rmpl_light(&models[1], 0, LIGHTING_CLASSIC).lightCount, 1);
}

/* #2889: Enhanced reads relief off a texture at the battlefield's scale. A head filling the view got grey blotches two
 * pixels wide, so a portrait is lit the classic way while the world and the menus keep the player's choice. */
TEST(renderer_model, portrait_is_lit_the_classic_way_under_enhanced_lighting) {
    mdxModel_t const mdx = { 0 };
    T_EQ(rmpl_light(&mdx, RDF_PORTRAIT, LIGHTING_ENHANCED).scene.mode, LIGHTING_CLASSIC);
    T_EQ(rmpl_light(&mdx, 0, LIGHTING_ENHANCED).scene.mode, LIGHTING_ENHANCED);
}
