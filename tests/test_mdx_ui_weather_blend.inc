/*
 * test_mdx_ui_weather_blend.inc - Weather.slk alphaMode picks the blend retail 1.29.2 draws a weather row with
 * (included by test_mdx_ui.c, which owns the weather harness). Issue #420: every row drew with normal blending, so
 * alphaMode 1's textures on black (LRaa's rays of light, the FD dungeon fogs) showed their background as dark streaks.
 * The retail values are the Frida traces in docs/games/warcraft-3/weather.md (Retail Weather Alpha).
 */

/* Rows shaped as the shipped ones the retail traces captured: RLhr (alphaMode 0) draws GL_SRC_ALPHA,
 * GL_ONE_MINUS_SRC_ALPHA; RAlr, LRaa and FDwh (alphaMode 1) draw GL_SRC_ALPHA, GL_ONE, the shared particle path's
 * BLEND_MODE_ADD. */
TEST(mdx_ui, wc3_weather_alpha_mode_selects_traced_retail_blend) {
    static struct { uint32_t id, mode; bool head; BLEND_MODE blend; } const rows[] = {
        { MAKEFOURCC('R','L','h','r'), 0, false, BLEND_MODE_BLEND },
        { MAKEFOURCC('R','A','l','r'), 1, false, BLEND_MODE_ADD },
        { MAKEFOURCC('L','R','a','a'), 1, false, BLEND_MODE_ADD },
        { MAKEFOURCC('F','D','w','h'), 1, true, BLEND_MODE_ADD },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        w3WeatherArt_t art = { .id = rows[i].id, .alphaMode = rows[i].mode, .emissionRate = 1.0f, .lifespan = 1.0f,
            .particles = 10, .head = rows[i].head, .tail = !rows[i].head, .alphaMid = 255, .rows = 1, .columns = 1,
            .tailLength = 2.0f, .velocity = 10.0f };
        cparticle_t *p = weather_test_run(&art, 1000, 1);
        T_EQ(p->blend_mode, rows[i].blend);
    }
}

/* A head-and-tail row draws both primitives with its alphaMode's blend, not only the first one. */
TEST(mdx_ui, wc3_weather_alpha_mode_blend_reaches_head_and_tail) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .alphaMode = 1, .emissionRate = 1.0f, .lifespan = 1.0f,
        .particles = 10, .head = true, .tail = true, .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);
    T_EQ(p->blend_mode, BLEND_MODE_ADD);
    T_ASSERT(p->next != NULL);
    T_EQ(p->next->blend_mode, BLEND_MODE_ADD);
}

/* 1.29.2's snow falls over every blended layer, those of plane 1 too (#2942, world-layers.j): weather draws with what
 * R_DrawParticles has left, after the models' layers and particles of every authored plane. Ours lay under them. */
TEST(mdx_ui, wc3_weather_draws_over_every_models_particles) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('S','N','h','s'), .emissionRate = 1.0f, .lifespan = 1.0f,
        .particles = 10, .head = true, .tail = true, .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);
    T_ASSERT(p && p->next);
    FOR_LOOP(i, 2) T_ASSERT((i ? p->next : p)->priority > 100 && !(i ? p->next : p)->placed); /* FireFront's plane */
    R_OpenParticlePass();
    T_ASSERT(!R_ParticlesUnder(100, 0));
    R_ClearParticles();
}

/* No shipped row has an alphaMode above 1 and none is traced: such a row keeps alphaMode 0's blend (reported once
 * when the row resolves) rather than a guess. */
TEST(mdx_ui, wc3_weather_untraced_alpha_mode_keeps_mode_zero_blend) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .alphaMode = 2, .emissionRate = 1.0f, .lifespan = 1.0f,
        .particles = 10, .tail = true, .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);
    T_EQ(p->blend_mode, BLEND_MODE_BLEND);
}
