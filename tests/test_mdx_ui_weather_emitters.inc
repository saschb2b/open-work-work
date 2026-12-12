/*
 * test_mdx_ui_weather_emitters.inc - the lifetime and visibility of retail 1.29.2's weather cell emitters (included by
 * test_mdx_ui.c after test_mdx_ui_weather_cells.inc, whose 5 x 5 cell harness it uses). A cell's emitter is made by
 * the first effect of its category and keyed on that effect's rawcode: enabling and removing match the rawcode, so
 * the emitter outlives its creator while other effects hold references (docs/games/warcraft-3/weather-cells.md).
 */

/* Sheep Tag's LRaa and LRma share the "other" category. Removing LRaa drops only its own reference: LRma's keeps the
 * emitter LRaa made alive, still drawing LRaa's row (Warcraft III.exe 1.29.2, VA 0x007959b0). */
TEST(mdx_ui, wc3_weather_cell_emitter_outlives_its_creator) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 20.0f),
                              weather_cells_art(MAKEFOURCC('L','R','m','a'), 10.0f) };
    box2_t cell = { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } };
    box2_t bounds[] = { cell, cell };
    bool enabled[] = { true, true };

    weather_cells_setup(arts, bounds, enabled, 2);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 20);
    weather_cells_states[0] = weather_cells_states[1];
    tr.viewDef.num_weather_effects = 1;
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 40);
    T_EQ(R_CountParticlesForEmitter(2), 0);
}

/* EnableWeatherEffect switches the emitter its rawcode made, whichever effect of that rawcode made it (VA 0x00795ad0):
 * a second, enabled LRaa turns on the emitter the first, disabled LRaa owns. */
TEST(mdx_ui, wc3_weather_cell_enable_matches_the_emitters_rawcode) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 6.0f),
                              weather_cells_art(MAKEFOURCC('L','R','a','a'), 6.0f) };
    box2_t cell = { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } };
    box2_t bounds[] = { cell, cell };
    bool enabled[] = { false, true };

    weather_cells_setup(arts, bounds, enabled, 2);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1) + R_CountParticlesForEmitter(2), 6);
}

/* Retail updates only the cells in view: Prologue01's rain covers 64 cells, 23 emitted in the density trace. A camera
 * whose view holds the western two columns of the 5 x 5 grid gets the emitters of those 10 cells only. */
TEST(mdx_ui, wc3_weather_only_cells_in_view_emit) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','m','a'), 1.0f) };
    box2_t bounds[] = { { .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f } } };
    bool enabled[] = { true };
    mat4_t view;

    weather_cells_setup(arts, bounds, enabled, 1);
    Matrix4_ortho(&view, -1100.0f, -1.0f, -1100.0f, 1600.0f, -1000.0f, 1000.0f); /* rows reach y = 1536 */
    Frustum_Calculate(&view, &tr.viewDef.frustum);
    tr.viewDef.rdflags &= ~RDF_NOFRUSTUMCULL;
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 10);
    for (cparticle_t const *p = active_particles; p; p = p->next) T_ASSERT(p->org.x <= 0.0f);
}
