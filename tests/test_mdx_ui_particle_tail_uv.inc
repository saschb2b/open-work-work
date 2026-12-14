/* A tail's texture runs along the streak (#1943). Forcewall.mdx's BlizParticle01 streaks with ForceField.blp, whose U
 * runs blue (0) to white (1) and whose V fades at both edges; 1.29.2 draws each streak white at its tail end, on the
 * ground, and blue fading out at its head. Weather's rainTail.blp (32x16) lies the same way: bright at low U. Mapping U
 * across the streak drew every streak blue on one side and white on the other at full height, a solid white wall. */
TEST(mdx_ui, a_tail_maps_u_along_the_streak_from_its_head_and_v_across) {
    test_particles_reset();
    FOR_LOOP(i, 2) {
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128,
            .size = {1, 1, 1}, .size_value_scale = 1, .size_time_scale = 1, .blend_mode = BLEND_MODE_ADD,
            .tail = i ? (vec3_t){0, 0, 400} : (vec3_t){0} };
    }
    R_DrawParticles();
    T_EQ(pcap.verts, 12);
    FOR_LOOP(k, pcap.verts) {
        particleVertex_t const *v = (particleVertex_t const *)(pcap.drawn + k * sizeof(particleVertex_t));
        bool const tail = v->tail.z != 0, x = v->axis[0], y = v->axis[1];
        /* axis.y is 1 at the head and 0 at the tail end; axis.x crosses the streak (or a billboard's width) */
        if (tail) {
            T_FEQ(v->uv[0], y ? 0.0f : 1.0f, 0.01f);
            T_FEQ(v->uv[1], x ? 0.0f : 1.0f, 0.01f);
        } else {
            T_FEQ(v->uv[0], x ? 1.0f : 0.0f, 0.01f); /* a billboard keeps U across */
        }
    }
    test_particles_reset();
}
