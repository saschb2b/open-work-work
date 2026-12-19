/* Plane-0 particles under the blended layers (#2218). The Banshee's BlizParticle03Stand (Additive, Dust5A, plane 0)
 * glows from inside its body, whose robe is two Blend layers at alpha 0.66, also of plane 0. 1.29.2 draws the robe
 * over the glow: the haze shows round the Banshee and dimly through the robe. Drawn after the robe, the glow lit the
 * whole body lavender to white. A positive plane (BloodElfBall's FireFront, 100) still draws over the layers. */

static void particle_plane_spawn(int priority) {
    cparticle_t *p = R_SpawnParticle();
    *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128,
        .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .blend_mode = BLEND_MODE_ADD,
        .priority = priority };
}

TEST(mdx_ui, plane_zero_particles_draw_behind_the_blended_layers) {
    test_particles_reset();
    particle_plane_spawn(0);
    particle_plane_spawn(100);
    R_OpenParticlePass();
    R_DrawParticlesUnder(0, 0);
    T_EQ(pcap.draws, 1); T_EQ(pcap.count[0], 6);
    R_DrawParticles();
    T_EQ(pcap.draws, 2); T_EQ(pcap.count[1], 6);
    test_particles_reset();
}
