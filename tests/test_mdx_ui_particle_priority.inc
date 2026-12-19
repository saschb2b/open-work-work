/* Particle draw priority (#940). The Wisp's BlizParticleBlack (Blend, black CloudSingleFlat, PriorityPlane -100)
 * darkens the ground behind the additive sparks of BlizParticle01 (PriorityPlane 0); 1.29.2 shows a bright star
 * over a dark halo. Drawn in spawn order, each frame's black cloud lands over the sparks of the frames before it and
 * the Wisp shows a black core. BloodElfBall's FireBack (-10) and FireFront (100) name the direction: lower is
 * behind, drawn first. */

/* Spawn one Wisp-shaped pair per frame, sparks before the black cloud as the model lists them. */
static void particle_priority_spawn_wisp(uint32_t frames) {
    FOR_LOOP(i, frames) {
        FOR_LOOP(k, 2) {
            cparticle_t *p = R_SpawnParticle();
            *p = (cparticle_t){ .next = p->next, .texture = particle_textures + k, .lifespan = 1, .midtime = 128,
                .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .org = {(float)i, (float)k, 0},
                .blend_mode = k ? BLEND_MODE_BLEND : BLEND_MODE_ADD, .priority = k ? -100 : 0 };
        }
    }
}

TEST(mdx_ui, lower_priority_particles_draw_first_and_equal_ones_draw_oldest_first) {
    test_particles_reset();
    particle_priority_spawn_wisp(3);
    R_DrawParticles();
    /* One upload, the three black clouds as one Blend batch, then the three sparks as one additive batch. */
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 2); T_EQ(pcap.verts, 36);
    T_EQ(pcap.sources[0], GL_SRC_ALPHA); T_EQ(pcap.dests[0], GL_ONE_MINUS_SRC_ALPHA);
    T_EQ(pcap.textures[0], particle_textures[1].texid); T_EQ(pcap.count[0], 18);
    T_EQ(pcap.sources[1], GL_SRC_ALPHA); T_EQ(pcap.dests[1], GL_ONE);
    T_EQ(pcap.textures[1], particle_textures[0].texid); T_EQ(pcap.count[1], 18);
    /* Within a priority the oldest draws first and the newest lands on top (#1184). */
    particleVertex_t const *v = (particleVertex_t const *)pcap.drawn;
    FOR_LOOP(n, 6) {
        T_FEQ(v[n * 6].position.x, (float)(n % 3), 0.0001f);
        T_FEQ(v[n * 6].position.y, n < 3 ? 1.0f : 0.0f, 0.0001f);
    }
    /* The order holds as the list is rebuilt the next frame, with new spawns at its head. */
    test_particles_reset();
    particle_priority_spawn_wisp(1);
    R_DrawParticles();
    particle_priority_spawn_wisp(1);
    pcap.draws = 0; pcap.verts = 0;
    R_DrawParticles();
    T_EQ(pcap.draws, 2); T_EQ(pcap.dests[0], GL_ONE_MINUS_SRC_ALPHA); T_EQ(pcap.dests[1], GL_ONE);
    T_EQ(pcap.count[0], 12); T_EQ(pcap.count[1], 12);
    test_particles_reset();
}

/* A view that draws particles opens its pass: the alpha pass draws the priorities of 0 and below with the models'
 * blended layers (the Wisp's cloud, then its sparks; #2218 moved plane 0 there), R_DrawParticles the positive ones
 * after them, and the list ages once. A view that does not open it (a portrait without isolated particles) draws
 * none in its alpha pass. */
TEST(mdx_ui, an_open_pass_draws_its_particles_once_and_ages_them_once) {
    test_particles_reset();
    particle_priority_spawn_wisp(2);
    tr.viewDef.deltaTime = 100;
    T_ASSERT(!R_ParticlesUnder(0, 0));
    R_DrawParticlesUnder(0, 0);
    T_EQ(pcap.draws, 0); T_EQ(pcap.uploads, 0);
    R_OpenParticlePass();
    T_ASSERT(R_ParticlesUnder(0, 0));
    R_DrawParticlesUnder(0, 0);
    T_ASSERT(!R_ParticlesUnder(0, 0));
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 2); T_EQ(pcap.count[0], 12); T_EQ(pcap.count[1], 12);
    T_EQ(pcap.dests[0], GL_ONE_MINUS_SRC_ALPHA); T_EQ(pcap.textures[0], particle_textures[1].texid);
    T_EQ(pcap.dests[1], GL_ONE); T_EQ(pcap.textures[1], particle_textures[0].texid);
    R_DrawParticles();
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 2); /* nothing of a positive plane is left to draw */
    FOR_EACH_LIST(cparticle_t const, p, active_particles) T_FEQ(p->time, 0.1f, 0.0001f);
    /* The pass closed: the next view's R_DrawParticles ages and draws both sides again. */
    R_DrawParticles();
    T_EQ(pcap.draws, 4);
    FOR_EACH_LIST(cparticle_t const, p, active_particles) T_FEQ(p->time, 0.2f, 0.0001f);
    test_particles_reset();
}
