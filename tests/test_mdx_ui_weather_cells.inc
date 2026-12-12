/*
 * test_mdx_ui_weather_cells.inc - retail 1.29.2 spreads a weather effect over 512-unit cells laid from the terrain's
 * corner, one emitter per cell and category (issue #473; docs/games/warcraft-3/weather.md, Retail Weather Cells).
 * Included by test_mdx_ui.c, which owns the weather harness and stubs the terrain as (-256,-256)-(1792,1792), so
 * cell 0 spans -256..256. One emitter used to drive a whole effect, so sparse rows such as LRaa's rays of light
 * almost vanished.
 */

#define WEATHER_CELLS_MAX 3 // effects and rows; the most one test below needs

static w3WeatherArt_t weather_cells_art[WEATHER_CELLS_MAX];
static wc3WeatherEffect_t weather_cells_state[WEATHER_CELLS_MAX];

/* A tail row emitting rate particles a second that outlive the test, named by rawcode. */
static w3WeatherArt_t weather_cells_row(uint32_t id, float rate) {
    return (w3WeatherArt_t){ .id = id, .texFile = "t", .emissionRate = rate, .lifespan = 100.0f, .particles = 1,
        .tail = true, .rows = 1, .columns = 1, .tailLength = 1.0f, .velocity = -10.0f };
}

/* Index the rows as R_WeatherRegisterMap would and hand the renderer a view holding the first `effects` states. */
static void weather_cells_setup(uint32_t rows, uint32_t effects) {
    ri.MemAlloc = calloc_test; ri.MemFree = free;
    R_ClearParticles();
    R_WeatherInit();
    weather_rng = 0x7f4a7c15u;
    FS_SLKFreeIndex(&weather_index);
    FS_SLKBuildIndex(&weather_index, weather_cells_art, rows, sizeof(*weather_cells_art));
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOFRUSTUMCULL, .num_weather_effects = effects,
        .weather_effects = weather_cells_state };
}

static void weather_cells_step(uint32_t ms) { tr.viewDef.deltaTime = ms; R_WeatherEmit(); }

/* Live particles of one effect's emitters whose origin lies inside box. */
static uint32_t weather_cells_count(uint32_t handle, box2_t box) {
    uint32_t n = 0;
    for (cparticle_t const *p = active_particles; p; p = p->next)
        n += p->emitter_id == handle && p->org.x >= box.min.x && p->org.x <= box.max.x &&
            p->org.y >= box.min.y && p->org.y <= box.max.y;
    return n;
}

static box2_t weather_cells_box(float x0, float y0, float x1, float y1) { return (box2_t){ { x0, y0 }, { x1, y1 } }; }

/* A rectangle over two cells gets two emitters, each at the row's full rate and spawning over its own cell. */
TEST(mdx_ui, wc3_weather_gives_each_covered_cell_its_own_emitter) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('L','R','a','a'), 10.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 600, 100) };
    weather_cells_setup(1, 1);
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 10);
    T_EQ(weather_cells_count(1, weather_cells_box(256, -256, 768, 256)), 10);
    T_EQ(weather_cells_count(1, weather_cells_box(-10000, -10000, 10000, 10000)), 20);
}

/* A cell emits over all of itself even where the rectangle covers only a corner of it. */
TEST(mdx_ui, wc3_weather_cell_emits_beyond_the_rectangle_inside_it) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('L','R','a','a'), 50.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-250, -250, -240, -240) };
    weather_cells_setup(1, 1);
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 50);
    T_ASSERT(weather_cells_count(1, weather_cells_box(0, 0, 256, 256)) > 0);
}

/* Retail never reads Weather.slk's particles column: a row naming 1 still keeps rate * time particles alive. */
TEST(mdx_ui, wc3_weather_particles_column_caps_nothing) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('L','R','a','a'), 10.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_setup(1, 1);
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 10);
}

/* Rain and fog enabled in one cell are two emitters sharing the cell: each runs at half its row's rate. */
TEST(mdx_ui, wc3_weather_categories_in_one_cell_split_the_rate) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('R','A','l','r'), 10.0f);
    weather_cells_art[1] = weather_cells_row(MAKEFOURCC('F','D','w','h'), 10.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_state[1] = (wc3WeatherEffect_t){ .handle = 2, .effect_id = weather_cells_art[1].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_setup(2, 2);
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 5);
    T_EQ(weather_cells_count(2, weather_cells_box(-256, -256, 256, 256)), 5);
}

/* Sheep Tag's pen: LRaa then LRma over one cell share the "other" slot, which the first created owns; LRma's enable
 * finds no emitter of its own rawcode there, so the cell shows LRaa alone. The snapshot lists the newer effect first,
 * as a server slot reused after a removal can; creation order is the handle's. */
TEST(mdx_ui, wc3_weather_first_effect_of_a_category_owns_the_cell) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('L','R','a','a'), 10.0f);
    weather_cells_art[1] = weather_cells_row(MAKEFOURCC('L','R','m','a'), 10.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 2, .effect_id = weather_cells_art[1].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_state[1] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_setup(2, 2);
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 10);
    T_EQ(weather_cells_count(2, weather_cells_box(-10000, -10000, 10000, 10000)), 0);
}

/* The shared emitter answers only its creator's rawcode: disabling LRma leaves it running, and removing LRaa leaves
 * it alive on LRma's reference, still drawing LRaa (VA 0x00795ad0, 0x007959b0). */
TEST(mdx_ui, wc3_weather_shared_emitter_outlives_its_creator) {
    weather_cells_art[0] = weather_cells_row(MAKEFOURCC('L','R','a','a'), 10.0f);
    weather_cells_art[1] = weather_cells_row(MAKEFOURCC('L','R','m','a'), 10.0f);
    weather_cells_state[0] = (wc3WeatherEffect_t){ .handle = 1, .effect_id = weather_cells_art[0].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_state[1] = (wc3WeatherEffect_t){ .handle = 2, .effect_id = weather_cells_art[1].id, .enabled = 1,
        .bounds = weather_cells_box(-100, -100, 100, 100) };
    weather_cells_setup(2, 2);
    weather_cells_step(1000);
    weather_cells_state[1].enabled = 0;
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 20);
    weather_cells_state[0] = weather_cells_state[1];
    tr.viewDef.num_weather_effects = 1;
    weather_cells_step(1000);
    T_EQ(weather_cells_count(1, weather_cells_box(-256, -256, 256, 256)), 30);
}
