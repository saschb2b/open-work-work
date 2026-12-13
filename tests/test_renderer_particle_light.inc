/* The Shade's smoke is shaded even though the first two PRE2 segments
 * are neutral grey. Only the unit day/night model tints it (#1162). */
TEST(renderer_model, shaded_particles_take_unit_light_on_all_segments) {
    mdxParticleEmitter_t emitter = { .LifeSpan = 1, .EmissionRate = 50, .Time = 0.5f,
        .Alpha = {200, 150, 5}, .ParticleScaling = {1, 1, 1}, .Rows = 1, .Columns = 1,
        .SegmentColor = {1,1,1, 0.5f,0.5f,0.5f, 0,0,1} };
    mdxModel_t model = { .emitters = &emitter };
    renderEntity_t entity = { .frame = 10, .oldframe = 5 };
    viewDef_t saved = tr.viewDef;
    int mode = tr.scene.mode;
    mat4_t matrix;
    Matrix4_identity(&matrix);
    Matrix4_identity(&node_matrices[0]);
    tr.scene.mode = LIGHTING_CLASSIC;
    tr.viewDef = (viewDef_t){ .deltaTime = 20,
        .terrainLight = { .valid = true, .ambient = {1, 0, 0}, .ambient_intensity = 1 },
        .entityLight = { .valid = true, .dir = {0, 0, 1}, .intensity = 0.5f,
            .color = {0, 0.5f, 1}, .ambient = {0.5f, 0.5f, 0.5f}, .ambient_intensity = 0.5f } };
    emit_count = 0;
    MDLX_RenderParticleEmitters(&entity, &model, &matrix);
    T_EQ(emit_count, 1);
    T_EQ(emitted[0].color[0].r, 64);
    T_EQ(emitted[0].color[0].g, 128);
    T_EQ(emitted[0].color[0].b, 191);
    T_EQ(emitted[0].color[0].a, 200);
    T_EQ(emitted[0].color[1].g, 64);
    T_EQ(emitted[0].color[2].b, 191);
    T_EQ(emitted[0].color[2].a, 5);

    emitter.node.flags = MDLXNODE_Unshaded_EmitterUsesMdl;
    MDLX_RenderParticleEmitters(&entity, &model, &matrix);
    emitter.node.flags = 0;
    tr.viewDef.rdflags = RDF_NOWORLDMODEL;
    MDLX_RenderParticleEmitters(&entity, &model, &matrix);
    tr.viewDef.rdflags = 0;
    tr.scene.mode = LIGHTING_ENHANCED;
    MDLX_RenderParticleEmitters(&entity, &model, &matrix);
    tr.scene.mode = LIGHTING_CLASSIC;
    tr.viewDef.entityLight.valid = false;
    MDLX_RenderParticleEmitters(&entity, &model, &matrix);
    T_EQ(emit_count, 5);
    for (int i = 1; i < 5; i++) T_EQ(emitted[i].color[0].g, 255);
    tr.scene.mode = mode;
    tr.viewDef = saved;
}
