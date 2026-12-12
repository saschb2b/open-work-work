/*
 * test_mdx_ui_weather_cells.inc - retail 1.29.2's weather cells (included by test_mdx_ui.c, which owns the weather
 * harness). Issue #473: one emitter drove a whole weather effect at the row's per-emitter emrate, so sparse rows such
 * as LRaa (rays of light over Sheep Tag's pen) almost vanished. Retail tiles the terrain into 512-unit cells and gives
 * each cell an emitter per weather category; docs/games/warcraft-3/weather.md (Retail Weather Cells) has the trace.
 */

/* Terrain corners from (-1024,-1024) to (1024,1024): 2048 units, so floor(2048/512)+1 = 5 cells a side, 25 cells.
 * The default camera window (origin, radius 1024) covers all of them. */
static war3map_t weather_cells_world = { .center = { -1024.0f, -1024.0f }, .width = 17, .height = 17 };
static wc3WeatherEffect_t weather_cells_states[3];

static w3WeatherArt_t weather_cells_art(uint32_t id, float rate) {
    return (w3WeatherArt_t){ .id = id, .emissionRate = rate, .lifespan = 10.0f, .head = false, .tail = true,
        .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = -10.0f };
}

/* Effects are registered in handle order, the order the script created them. */
static void weather_cells_setup(w3WeatherArt_t const *arts, box2_t const *bounds, bool const *enabled, uint32_t count) {
    w3WeatherArt_t first = arts[0];

    weather_test_setup(&first);
    tr.world = &weather_cells_world;
    tr.viewDef.num_weather_effects = count;
    tr.viewDef.weather_effects = weather_cells_states;
    memset(weather_effects, 0, sizeof(weather_effects));
    FOR_LOOP(i, count) {
        weather_cells_states[i] = (wc3WeatherEffect_t){ .handle = i + 1, .effect_id = arts[i].id,
            .enabled = enabled[i], .bounds = bounds[i] };
        weather_effects[i] = (renderWeatherEffect_t){ .inuse = true, .enabled = enabled[i], .handle = i + 1,
            .effect_id = arts[i].id, .bounds = bounds[i], .art = arts + i, .texture = &weather_test_effect_texture };
    }
}

static int32_t weather_cells_index(float coordinate) {
    return (int32_t)floorf((coordinate + 1024.0f) / 512.0f);
}

/* A rectangle over 3 x 2 cells gets 6 emitters, each emitting the row's emrate. */
TEST(mdx_ui, wc3_weather_emits_rate_per_overlapped_512_unit_cell) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 1.0f) };
    box2_t bounds[] = { { .min = { -700.0f, -900.0f }, .max = { 300.0f, -100.0f } } };
    bool enabled[] = { true };
    uint32_t seen = 0;

    weather_cells_setup(arts, bounds, enabled, 1);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 6);
    for (cparticle_t const *p = active_particles; p; p = p->next) {
        int32_t x = weather_cells_index(p->org.x), y = weather_cells_index(p->org.y);
        T_ASSERT(x >= 0 && x <= 2 && y >= 0 && y <= 1);
        if (x >= 0 && x <= 2 && y >= 0 && y <= 1) seen |= 1u << (y * 3 + x);
    }
    T_EQ(seen, 0x3fu);
}

/* An emitter covers its whole cell, not only the part of the cell inside the effect's rectangle. */
TEST(mdx_ui, wc3_weather_cell_emitter_covers_its_whole_cell) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 50.0f) };
    box2_t bounds[] = { { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } } };
    bool enabled[] = { true };
    bool outside_rect = false;

    weather_cells_setup(arts, bounds, enabled, 1);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 50);
    for (cparticle_t const *p = active_particles; p; p = p->next) {
        T_ASSERT(p->org.x >= -512.0f && p->org.x <= 0.0f && p->org.y >= -512.0f && p->org.y <= 0.0f);
        outside_rect |= p->org.x < -200.0f || p->org.x > -100.0f || p->org.y < -200.0f || p->org.y > -100.0f;
    }
    T_ASSERT(outside_rect);
}

/* Sheep Tag v8.0: LRaa over the pen, then LRma over the whole map. Both are category "other" (neither R, S, F nor W),
 * so the pen's cell keeps the emitter LRaa made first and LRma adds none there. */
TEST(mdx_ui, wc3_weather_first_effect_of_a_category_owns_the_cell) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 4.0f),
                              weather_cells_art(MAKEFOURCC('L','R','m','a'), 1.0f) };
    box2_t bounds[] = { { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } },
                        { .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f } } };
    bool enabled[] = { true, true };

    weather_cells_setup(arts, bounds, enabled, 2);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 4);
    T_EQ(R_CountParticlesForEmitter(2), 24);
}

/* A cell's enabled emitters share the rate: rain (R) and rays (L) over one cell each emit emrate / 2. A disabled
 * owner still holds its category, so a later effect of that category adds nothing to the cell. */
TEST(mdx_ui, wc3_weather_cell_splits_rate_among_enabled_emitters) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('R','A','l','r'), 2.0f),
                              weather_cells_art(MAKEFOURCC('L','R','a','a'), 2.0f),
                              weather_cells_art(MAKEFOURCC('R','L','h','r'), 2.0f) };
    box2_t cell = { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } };
    box2_t bounds[] = { cell, cell, cell };
    bool enabled[] = { true, true, true };
    bool rain_off[] = { false, true, true };

    weather_cells_setup(arts, bounds, enabled, 3);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 1);
    T_EQ(R_CountParticlesForEmitter(2), 1);
    T_EQ(R_CountParticlesForEmitter(3), 0);

    weather_cells_setup(arts, bounds, rain_off, 3);
    weather_test_step(1000);
    T_EQ(R_CountParticlesForEmitter(1), 0);
    T_EQ(R_CountParticlesForEmitter(2), 2);
    T_EQ(R_CountParticlesForEmitter(3), 0);
}

/* The emitter sits at the row's height above the mean height of the terrain vertices in its cell. */
TEST(mdx_ui, wc3_weather_cell_emitter_height_is_mean_vertex_height) {
    w3WeatherArt_t arts[] = { weather_cells_art(MAKEFOURCC('L','R','a','a'), 3.0f) };
    box2_t bounds[] = { { .min = { -200.0f, -200.0f }, .max = { -100.0f, -100.0f } } };
    bool enabled[] = { true };

    arts[0].height = 100.0f;
    weather_cells_setup(arts, bounds, enabled, 1);
    weather_test_ground_slope = 0.5f; /* vertices x = -512 ... 0 in steps of 128: mean -256, height -128 */
    weather_test_step(1000);
    weather_test_ground_slope = 0.0f;
    T_EQ(R_CountParticlesForEmitter(1), 3);
    for (cparticle_t const *p = active_particles; p; p = p->next) T_FEQ(p->org.z, -28.0f, 0.001f);
}
