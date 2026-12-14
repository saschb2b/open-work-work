/* Draw order within one priority (#1184). A Shade's smoke trail is one Blend emitter: each puff fades as it ages, and
 * 1.29.2 lays the newest over the older ones (one puff every 0.5 s in a measured clip shows a brightness sawtooth of
 * that period). Drawn newest first, the faded oldest puff covered the fresh ones and the trail read brighter. */

/* Spawn one Blend puff at x = order, one per frame, aging the list in between as a running emitter does. */
static void pdo_spawn_puff(float order) {
    cparticle_t *p = R_SpawnParticle();
    *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 10, .midtime = 128,
        .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .org = {order, 0, 0},
        .blend_mode = BLEND_MODE_BLEND };
}

TEST(mdx_ui, a_smoke_trail_draws_its_newest_puff_on_top_across_frames) {
    test_particles_reset();
    tr.viewDef.deltaTime = 100;
    FOR_LOOP(i, 4) {
        pdo_spawn_puff((float)i);
        pcap.draws = 0, pcap.verts = 0;
        R_DrawParticles();
    }
    /* The last frame drew all four in one batch, oldest first: x 0, 1, 2, 3, the newest last and on top. */
    T_EQ(pcap.draws, 1); T_EQ(pcap.count[0], 24);
    particleVertex_t const *v = (particleVertex_t const *)pcap.drawn;
    FOR_LOOP(n, 4) T_FEQ(v[n * 6].position.x, (float)n, 0.0001f);
    test_particles_reset();
}
