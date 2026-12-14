/* #1421: 1.29.2 lights a model with the omni lights of the models beside it: Sheep Tag's crates glow warm at night next
 * to the lightning bolts and torches. A model takes, after its own lights, the last world view's lights that light it
 * by MDLX_MODEL_LIGHT_SHARE or more, and draws one by one, as an instanced batch has no lights of its own. We lit
 * each model by the day/night light and its own light nodes only. */
static uint32_t rmsl_draw(mdxModel_t const *mdx, float x) {
    mat4_t transform;
    renderEntity_t const entity = { .number = 1, .scale = 1.0f };
    mdxEntityDraw_t const draw = { .scene = &entity, .entity = &entity, .model = mdx, .transform = &transform };
    modelProg_t shader = { 0 };
    Matrix4_identity(&transform);
    Matrix4_translate(&transform, &(vec3_t){ x, 0.0f, 0.0f });
    MDLX_SetLighting(&shader, &draw);
    return shader.state.lightCount;
}

TEST(renderer_model, models_take_the_scene_lights_that_reach_them) {
    struct render_globals saved = tr;
    mdxLight_t light = { .type = MODELLIGHTTYPE_OMNI, .AttenuationStart = 80.0f, .AttenuationEnd = 200.0f,
                         .Color = { 1.0f, 1.0f, 1.0f }, .Intensity = 30.0f };
    mdxModel_t bolt = { .lights = &light }, crate = { 0 };
    mat4_t near, far;

    tr.render_phase = RENDER_PHASE_SOLID;
    tr.viewDef.rdflags = 0;
    tr.viewDef.entityLight = (environLight_t){ 0 };
    tr.viewDef.terrainLight = (environLight_t){ .dir = { 0.0f, 0.0f, 1.0f }, .color = { 1.0f, 1.0f, 1.0f },
                                                .intensity = 1.0f, .type = R_MODEL_LIGHT_DIRECT, .valid = true };
    MDLX_SceneLightsBegin();
    rmsl_draw(&bolt, 0.0f);
    MDLX_SceneLightsBegin();
    /* 0.39 * 30 * 80^2 / d^2: all of it at 200 units, 0.003 at 5000, under the 0.02 a light needs. */
    T_EQ(rmsl_draw(&crate, 200.0f), 2u); /* the day/night light and the bolt's */
    T_EQ(rmsl_draw(&crate, 5000.0f), 1u);
    T_EQ(rmsl_draw(&bolt, 0.0f), 2u); /* its own light, not again from the scene */
    Matrix4_identity(&near);
    Matrix4_translate(&near, &(vec3_t){ 200.0f, 0.0f, 0.0f });
    Matrix4_identity(&far);
    Matrix4_translate(&far, &(vec3_t){ 5000.0f, 0.0f, 0.0f });
    T_ASSERT(MDLX_SceneLightsReach(&near));
    T_ASSERT(!MDLX_SceneLightsReach(&far));
    tr = saved;
}
