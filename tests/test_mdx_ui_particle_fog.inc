/*
 * test_mdx_ui_particle_fog.inc - which particles take the view's distance fog (included by test_mdx_ui.c, which owns the
 * draw capture and the weather harness). 1.29.2 fades blended and cut-out particles unless the model marks their emitter
 * Unfogged, never additive or modulated ones, and every weather row whose useFog is set, whatever its blend (#3131,
 * tools/parity/probes/input-fog-things.j). Ours drew all of them at full strength over ground that had faded away.
 */

TEST(mdx_ui, weather_takes_the_distance_fog_when_its_row_says_so) {
    FOR_LOOP(i, 4) {
        w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .alphaMode = i & 1, .useFog = i & 2, .emissionRate = 1.0f,
            .lifespan = 1.0f, .particles = 10, .head = true, .tail = true, .rows = 1, .columns = 1, .tailLength = 2.0f,
            .velocity = 10.0f };
        cparticle_t *p = weather_test_run(&art, 1000, 1);
        T_ASSERT(p && p->next);
        T_EQ(p->fogged, (bool)art.useFog); T_EQ(p->next->fogged, (bool)art.useFog);
    }
}

/* A particle that takes the fog and one that does not never share a draw; outside fog neither does. */
TEST(mdx_ui, fogged_particles_draw_apart_from_the_others) {
    FOR_LOOP(fog, 2) {
        test_particles_reset();
        tr.viewDef.fogEnable = fog;
        tr.viewDef.fogColor = (vec3_t){ 0.25f, 0.5f, 0.75f };
        tr.viewDef.fogStart = 3000; tr.viewDef.fogEnd = 5000;
        FOR_LOOP(i, 4) {
            cparticle_t *p = R_SpawnParticle();
            T_ASSERT(!p->fogged);
            *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128,
                .size = {1, 1, 1}, .blend_mode = BLEND_MODE_BLEND, .fogged = i < 2 };
        }
        R_DrawParticles();
        T_EQ(pcap.draws, 2); T_EQ(pcap.count[0], 12); T_EQ(pcap.count[1], 12);
        T_EQ(pcap.fogs[0], fog); T_EQ(pcap.fogs[1], false);
        T_FEQ(particles_resources.shader.state.fogColor.y, 0.5f, 0.0001f);
        T_FEQ(particles_resources.shader.state.fogParams.x, 3000, 0.01f);
        T_FEQ(particles_resources.shader.state.fogParams.y, 5000, 0.01f);
    }
    test_particles_reset();
}
