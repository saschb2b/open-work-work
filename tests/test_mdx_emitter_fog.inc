/* #3131, measured with tools/parity/probes/input-fog-things.j: 1.29.2 fades blended and cut-out particles into the distance
 * fog unless the model marks their emitter Unfogged, and never additive or modulated ones. */
TEST(renderer_model, mdx_particles_take_the_fog_by_their_blend_and_flag) {
    mdxParticleEmitter_t emitter = { .node.node_id = 0, .LifeSpan = 1, .EmissionRate = 100, .Speed = 1,
        .Alpha = {255, 255, 255}, .ParticleScaling = {1, 1, 1}, .Rows = 1, .Columns = 1 };
    FOR_LOOP(filter, MDX_PRE2_FILTER_COUNT) FOR_LOOP(unfogged, 2) {
        emitter.FilterMode = filter;
        emitter.node.flags = unfogged ? MDLXNODE_Unfogged : 0;
        test_xy_quad(&emitter, (vec3_t){ 1, 0, 0 }, (vec3_t){ 0, 0, 1 });
        T_EQ(emit_count, 1);
        T_EQ(emitted[0].fogged, !unfogged && (filter == MDX_PRE2_FILTER_BLEND || filter == MDX_PRE2_FILTER_ALPHAKEY));
    }
}
