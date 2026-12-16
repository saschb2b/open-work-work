/* A torch in a world without day/night models used to replace both the fixed sun and ambient, leaving the
 * unlit side of nearby foliage black. Exercise the torch's own draw and the next frame's neighbour lookup. */
TEST(renderer_model, world_sun_survives_local_lights_without_an_environment) {
    struct render_globals saved = tr;
    mdxLight_t light = { .type = MODELLIGHTTYPE_OMNI, .AttenuationStart = 80, .Intensity = 30, .Color = { 1, 1, 1 } };
    mdxModel_t torch = { .lights = &light }, tree = { 0 };
    mat4_t transform;
    renderEntity_t entity = { .scale = 1 };
    mdxEntityDraw_t draw = { .scene = &entity, .entity = &entity, .model = &tree, .transform = &transform };
    modelProg_t shader = { 0 };

    tr.render_phase = RENDER_PHASE_SOLID;
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOFOG };
    Matrix4_identity(&tr.viewDef.lightMatrix);
    Matrix4_identity(&transform);
    Matrix4_translate(&transform, &(vec3_t){ 200, 0, 0 });
    MDLX_SceneLightsBegin();
    MDLX_SceneLightsBegin();
    MDLX_SetLighting(&shader, &draw);
    T_EQ(shader.state.lightCount, 1);
    mat4_t const sun = shader.state.lights[0];
    T_ASSERT(sun.v[12] > 0);
    T_EQ(rmsl_draw(&torch, 0), 2u);
    MDLX_SceneLightsBegin();
    MDLX_SetLighting(&shader, &draw);
    T_EQ(shader.state.lightCount, 2);
    T_ASSERT(!memcmp(&sun, &shader.state.lights[0], sizeof(sun)));
    T_EQ(rmsl_draw(&tree, 5000), 1u);

    /* A model-only scene still uses its authored lights alone. */
    tr.viewDef.rdflags = RDF_NOWORLDMODEL;
    T_EQ(rmsl_draw(&torch, 0), 1u);
    MDLX_SceneLightsBegin();
    tr = saved;
}
