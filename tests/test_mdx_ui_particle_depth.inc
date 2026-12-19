/* Particles among the layers of their plane. 1.29.2 draws one plane far to near, in an entity camera's view (#2034) and in
 * the world (#2942): the Wisp portrait's dust lies over its team glow, the eyes' red included, because its emitter is
 * nearer. The eye is at the origin here, so an emitter's pivot at {distance, 0, 0} is that far away. */

static void particle_depth_spawn(int priority, float distance, uint16_t rank, float x) {
    cparticle_t *p = R_SpawnParticle();
    *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128, .org = {x, 0, 0},
        .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .blend_mode = BLEND_MODE_BLEND,
        .priority = priority, .pivot = {distance, 0, 0}, .placed = true, .rank = rank, .emitter_id = rank + 1 };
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
    T_ASSERT(!R_ParticlesUnder(0, 80)); /* the next, nearer layer: nothing lies between the two */
    R_DrawParticlesUnder(0, 80);
    T_EQ(pcap.draws, 1);
    T_ASSERT(R_ParticlesUnder(0, 60));
    R_DrawParticlesUnder(1, 300); /* a layer of plane 1 comes after all of plane 0 */
    T_EQ(pcap.verts, 24); T_FEQ(particle_depth_x(3), 1, 0.001f);
    R_DrawParticles();
    T_EQ(pcap.verts, 30); T_FEQ(particle_depth_x(4), 3, 0.001f);
    T_EQ(pcap.uploads, 1); /* one upload for the whole pass, its one batch drawn in three parts */
    FOR_EACH_LIST(cparticle_t const, p, active_particles) T_FEQ(p->time, 0.1f, 0.0001f);
    /* The next view starts over. */
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 100);
    T_EQ(pcap.verts, 48);
    R_DrawParticles();
    test_particles_reset();
}

TEST(mdx_ui, an_emitters_particles_keep_together_and_follow_it) {
    test_particles_reset();
    FOR_LOOP(i, 2) particle_depth_spawn(0, 50, 0, 1), particle_depth_spawn(0, 50, 1, 2);
    R_DrawParticles(); /* as far: the model's first emitter draws last, whatever the particles' ages */
    T_EQ(pcap.verts, 24);
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(n), n < 2 ? 2 : 1, 0.001f);
    R_PlaceParticles(1, &(vec3_t){ 70, 0, 0 }); /* it moved away */
    R_DrawParticles();
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(4 + n), n < 2 ? 1 : 2, 0.001f);
    R_DrawParticles(); /* its unit is gone: its particles stay where it was last */
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(8 + n), n < 2 ? 1 : 2, 0.001f);
    tr.scene.eye = (vec3_t){ 200, 0, 0 }; /* from the other side */
    R_DrawParticles();
    FOR_LOOP(n, 4) T_FEQ(particle_depth_x(12 + n), n < 2 ? 2 : 1, 0.001f);
    tr.scene.eye = (vec3_t){ 0 };
    test_particles_reset();
}

/* What draws between two runs of one pass has its own buffer: the pass's keeps the rest. */
TEST(mdx_ui, standalone_sprites_between_two_runs_leave_the_rest_alone) {
    test_particles_reset();
    particle_depth_spawn(0, 60, 0, 1);
    particle_depth_spawn(1, 60, 1, 2);
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 0);
    T_EQ(pcap.verts, 6);
    R_DrawBillboardSprite(particle_textures, &(vec3_t){ 5, 0, 0 }, 3, COLOR32_WHITE);
    R_DrawParticles();
    T_EQ(pcap.verts, 18); T_FEQ(particle_depth_x(1), 5, 0.001f); T_FEQ(particle_depth_x(2), 2, 0.001f);
    T_EQ(pcap.uploads, 2);
    test_particles_reset();
}

/* A particle spawned between two runs draws with the rest; the ones already drawn do not draw again. */
TEST(mdx_ui, a_particle_spawned_after_the_first_run_draws_with_the_rest) {
    test_particles_reset();
    tr.viewDef.deltaTime = 100;
    particle_depth_spawn(0, 60, 0, 1);
    particle_depth_spawn(1, 60, 1, 2);
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 0);
    particle_depth_spawn(0, 10, 2, 3);
    R_DrawParticles();
    T_EQ(pcap.verts, 18);
    FOR_LOOP(n, 3) T_FEQ(particle_depth_x(n), n == 0 ? 1 : n == 1 ? 3 : 2, 0.001f);
    T_FEQ(active_particles->time, 0, 0.0001f); /* new: the view's time is not added to it */
    T_FEQ(active_particles->next->time, 0.1f, 0.0001f);
    test_particles_reset();
}
