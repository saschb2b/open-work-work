/*
 * test_mdx_ui_weather_size.inc - how large a weather particle is (included by test_mdx_ui.c, which owns the weather
 * harness). Issue #3163: the size went into a byte of sixteenths, so no particle grew past 15.9, and it was the whole
 * width where 1.29.2 takes the scale to each side: the dungeon fogs (100), the wind (250) and the rays of light (30)
 * hardly showed. docs/games/warcraft-3/weather.md.
 */
TEST(mdx_ui, wc3_weather_particles_take_their_whole_scale) {
    static float const rows[][3] = {
        { 20.0f, 70.0f, 100.0f },    /* FDgh */
        { 250.0f, 250.0f, 250.0f },  /* WNcw */
        { 30.0f, 30.0f, 30.0f },     /* LRaa */
        { 3.5f, 3.5f, 3.5f },        /* SNhs */
        { 1.0f, 0.75f, 0.5f },       /* RAlr */
    };

    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f, .lifespan = 4.0f, .head = true,
            .tail = true, .midTime = 0.5f, .scaleStart = rows[i][0], .scaleMid = rows[i][1], .scaleEnd = rows[i][2] };
        cparticle_t *p = weather_test_run(&art, 1000, 1);
        for (; p; p = p->next) /* the head and the tail */
            FOR_LOOP(k, 3) T_FEQ(p->size[k] * p->size_value_scale, 2.0f * rows[i][k], rows[i][k] * 0.02f);
        T_FEQ(active_particles->size_time_scale, 0.25f, 0.0001f);
    }
}

/* A row whose particles stand still, or all leave the same way. */
static w3WeatherArt_t weather_size_row(float angle_x, float angle_y, float velocity) {
    return (w3WeatherArt_t){ .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 200.0f, .lifespan = 4.0f, .head = true,
        .midTime = 0.5f, .scaleStart = 1.0f, .scaleMid = 1.0f, .scaleEnd = 1.0f, .height = 100.0f,
        .angleX = angle_x, .angleY = angle_y, .velocity = velocity };
}

/* The emitter is the cell's square, turned with its particles' direction: angx about x, angy about y before it. Ours
 * lay flat at the row's height, so blowing snow (SNbs) and fog all started in one layer. */
TEST(mdx_ui, wc3_weather_angles_tilt_the_whole_emitter) {
    static struct { float angle_x, angle_y, slope_x, slope_y; } const rows[] = {
        { 0.0f, 0.0f, 0.0f, 0.0f },
        { 30.0f, 0.0f, 0.0f, 0.57735f },
        { 0.0f, 50.0f, -1.19175f, 0.0f },
        { 40.0f, 40.0f, -1.09538f, 0.83910f }, /* SNbs: tan 40 / cos 40 along x, tan 40 along y */
    };

    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        w3WeatherArt_t const art = weather_size_row(rows[i].angle_x, rows[i].angle_y, 0.0f);
        float lowest = FLT_MAX, highest = -FLT_MAX;
        for (cparticle_t *p = weather_test_run(&art, 1000, 200); p; p = p->next) {
            T_FEQ(p->org.z - art.height, rows[i].slope_x * p->org.x + rows[i].slope_y * p->org.y, 0.1f);
            lowest = MIN(lowest, p->org.z);
            highest = MAX(highest, p->org.z);
        }
        T_EQ(highest - lowest > 200.0f, i > 0);
    }
}

/* Where the particles drift: with the turn the other way round the two sides of this row would trade places. */
TEST(mdx_ui, wc3_weather_angles_turn_about_y_before_x) {
    w3WeatherArt_t const art = weather_size_row(30.0f, 45.0f, -100.0f);
    cparticle_t const *p = weather_test_run(&art, 1000, 200);
    T_FEQ(p->vel.x, -70.711f, 0.01f);
    T_FEQ(p->vel.y, 35.355f, 0.01f);
    T_FEQ(p->vel.z, -61.237f, 0.01f);
}

/* var is a share of the speed, on either side of it, and accel pulls down whatever the particle's path. */
TEST(mdx_ui, wc3_weather_variation_is_a_share_and_accel_pulls_down) {
    w3WeatherArt_t art = weather_size_row(90.0f, 0.0f, 200.0f);
    float slowest = FLT_MAX, fastest = 0.0f;

    art.variation = 0.5f;
    art.acceleration = 60.0f;
    for (cparticle_t *p = weather_test_run(&art, 1000, 200); p; p = p->next) {
        slowest = MIN(slowest, -p->vel.y);
        fastest = MAX(fastest, -p->vel.y);
        T_FEQ(p->accel.x, 0.0f, 0.001f); T_FEQ(p->accel.y, 0.0f, 0.001f); T_FEQ(p->accel.z, -60.0f, 0.001f);
    }
    T_ASSERT(slowest >= 100.0f && slowest < 110.0f);
    T_ASSERT(fastest <= 300.0f && fastest > 290.0f);
}

/* long turns the plane the latitude spreads in: at 0 the particles stay in one plane, on both sides of upright. */
TEST(mdx_ui, wc3_weather_longitude_turns_the_spread) {
    w3WeatherArt_t art = weather_size_row(0.0f, 0.0f, 100.0f);
    float west = 0.0f, east = 0.0f, side = 0.0f;

    art.latitude = 60.0f;
    for (cparticle_t *p = weather_test_run(&art, 1000, 200); p; p = p->next) {
        west = MIN(west, p->vel.x);
        east = MAX(east, p->vel.x);
        T_FEQ(p->vel.y, 0.0f, 0.001f);
    }
    T_ASSERT(west < -70.0f && east > 70.0f);
    art.longitude = 180.0f; /* every shipped row */
    for (cparticle_t *p = weather_test_run(&art, 1000, 200); p; p = p->next) side = MAX(side, fabsf(p->vel.y));
    T_ASSERT(side > 70.0f);
}
