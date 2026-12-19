
/* Particles among the layers of their plane (#2034). In an entity camera's view 1.29.2 draws one plane far to near: the
 * Wisp portrait's dust lies over its team glow, the eyes' red included, because its emitter is nearer. */

static void particle_depth_spawn(int priority, float distance, uint16_t rank, float x) {
    cparticle_t *p = R_SpawnParticle();
    *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128, .org = {x, 0, 0},
        .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .blend_mode = BLEND_MODE_BLEND,
        .priority = priority, .distance = distance, .rank = rank, .emitter_id = rank + 1 };
}

static float particle_depth_x(uint32_t n) { return ((particleVertex_t const *)pcap.drawn)[n * 6].position.x; }

TEST(mdx_ui, particles_draw_under_the_layers_that_are_no_farther) {
    test_particles_reset();
    tr.viewDef.deltaTime = 100;
    particle_depth_spawn(0, 60, 0, 1);
    particle_depth_spawn(0, 140, 1, 2);
    particle_depth_spawn(1, 200, 2, 3);
    particle_depth_spawn(-1, 10, 3, 4);
    particle_depth_spawn(0, 100, 4, 5);
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 100); /* a layer of plane 0, 100 away: the lower plane, the farther emitter, the one as far */
    T_EQ(pcap.uploads, 1); T_EQ(pcap.verts, 18);
    T_FEQ(particle_depth_x(0), 4, 0.001f); T_FEQ(particle_depth_x(1), 2, 0.001f); T_FEQ(particle_depth_x(2), 5, 0.001f);
    R_DrawParticlesUnder(0, 80); /* the next, nearer layer: nothing lies between the two */
    T_EQ(pcap.uploads, 1);
    R_DrawParticlesUnder(1, 300); /* a layer of plane 1 comes after all of plane 0 */
    T_EQ(pcap.verts, 24); T_FEQ(particle_depth_x(3), 1, 0.001f);
    R_DrawParticles();
    T_EQ(pcap.verts, 30); T_FEQ(particle_depth_x(4), 3, 0.001f);
    FOR_EACH_LIST(cparticle_t const, p, active_particles) T_FEQ(p->time, 0.1f, 0.0001f);
    /* The next view starts over. */
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 100);
    T_EQ(pcap.verts, 48);
    R_DrawParticles();
    test_particles_reset();
}

TEST(mdx_ui, an_emitters_particles_keep_together_and_follow_its_distance) {
    test_particles_reset();
    FOR_LOOP(i, 2) particle_depth_spawn(0, 50, 0, 1), particle_depth_spawn(0, 50, 1, 2);
    R_DrawParticles(); /* as far: the model's first emitter draws last, whatever the particles' ages */
    T_EQ(pcap.verts, 24);
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(n), n < 2 ? 2 : 1, 0.001f);
    R_PlaceParticles(1, 70); /* it moved away */
    R_DrawParticles();
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(4 + n), n < 2 ? 1 : 2, 0.001f);
    test_particles_reset();
}
