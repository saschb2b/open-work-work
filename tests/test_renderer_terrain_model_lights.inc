/* #1351: 1.29.2 lights the ground with the omni lights of the models around it; Sheep Tag's five YOlb lightning bolts
 * turn its dark night dirt orange. MDLX_SetLighting keeps each world model's omni lights for the next view's terrain
 * (MDLX_SceneLightsNear). A model sets its lights once per geoset and pass, and every copy used to light the ground
 * again; portraits and the shadow pass light no ground. */
static void rtml_draw(mdxModel_t const *mdx, float x, uint32_t flags) {
    mat4_t transform;
    renderEntity_t const entity = { .number = 1, .flags = flags, .scale = 1.0f };
    mdxEntityDraw_t const draw = { .scene = &entity, .entity = &entity, .model = mdx, .transform = &transform };
    modelProg_t shader = { 0 };
    Matrix4_identity(&transform);
    Matrix4_translate(&transform, &(vec3_t){ x, 0.0f, 0.0f });
    MDLX_SetLighting(&shader, &draw);
}

TEST(renderer_model, terrain_takes_each_model_light_once_nearest_first) {
    struct render_globals saved = tr;
    mdxLight_t light = { .type = MODELLIGHTTYPE_OMNI, .AttenuationStart = 80.0f, .AttenuationEnd = 200.0f,
                         .Color = { 1.0f, 1.0f, 1.0f }, .Intensity = 30.0f };
    mdxLight_t dark = light;
    mdxModel_t mdx = { .lights = &light }, unlit = { .lights = &dark };
    rModelLight_t out[BZ_MODEL_LIGHT_MAX];
    vec3_t const target = { 0.0f, 0.0f, 0.0f };

    dark.Intensity = 0.0f; /* KLAI at 0: no light to keep */
    tr.render_phase = RENDER_PHASE_SOLID;
    tr.viewDef.rdflags = 0;
    MDLX_SceneLightsBegin();
    rtml_draw(&mdx, 1000.0f, 0);
    rtml_draw(&mdx, 1000.0f, 0); /* the same bolt's second geoset */
    rtml_draw(&mdx, 100.0f, 0);
    rtml_draw(&unlit, 50.0f, 0);
    rtml_draw(&mdx, 10.0f, RF_PORTRAIT_LIGHTING);
    tr.render_phase = RENDER_PHASE_LIGHTS;
    rtml_draw(&mdx, 20.0f, 0);
    MDLX_SceneLightsBegin();

    T_EQ(MDLX_SceneLightsNear(&target, 0.0f, out, BZ_MODEL_LIGHT_MAX), 2);
    T_FEQ(out[0].pos.x, 100.0f, 0.001f);
    T_FEQ(out[1].pos.x, 1000.0f, 0.001f);
    T_FEQ(out[0].atten_start, 80.0f, 0.001f);
    T_FEQ(out[0].intensity, 30.0f, 0.001f);
    T_EQ(MDLX_SceneLightsNear(&target, 0.0f, out, 1), 1);
    T_FEQ(out[0].pos.x, 100.0f, 0.001f);
    /* A view that drew no models leaves the next terrain only the day/night light. */
    MDLX_SceneLightsBegin();
    T_EQ(MDLX_SceneLightsNear(&target, 0.0f, out, BZ_MODEL_LIGHT_MAX), 0);
    tr = saved;
}
