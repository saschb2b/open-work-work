/* Stains and footprints of SplatData as 1.29.2 lays them: at the height of their event node, with the row of Water below a
 * surface, with the row's Sound and its repeats (#3152, tools/parity/probes/input-splat-water.j). */

typedef struct {
    wc3SplatData_t rows[4], *saved_rows;
    wc3AnimSound_t *saved_sounds;
    uint32_t saved_count, saved_sound_count, saved_time;
    war3map_t const *saved_world;
    render_phase_t saved_phase;
    void (*saved_play)(cstring_t, vec3_t const *, float);
    mdxEvent_t event;
    mdxModel_t mdx;
    vec3_t pivot;
    renderEntity_t entity;
    war3mapVertex_t vertices[9];
    war3map_t map;
} stainTest_t;

static wc3AnimSound_t stain_sounds[] = {
    { .name = "DryStep", .files = "dry.wav", .directory = "Sounds", .volume = 127 },
    { .name = "WetStep", .files = "wet.wav", .directory = "Sounds", .volume = 127 },
};

/* Ground at 0; the two columns of corners in the east lie 40 below the water, the one in the west is dry. */
static void stain_test_begin(stainTest_t *t) {
    wc3SplatData_t const row = { .rows = 1, .columns = 1, .scale = 8, .lifespan = 1, .decay_time = 1, .lifespan_repeat = 1,
                                 .decay_repeat = 1, .texture = &test_splat_texture };
    *t = (stainTest_t){ .saved_rows = splat_data_rows, .saved_count = splat_data_count, .saved_sounds = anim_sound_rows,
        .saved_sound_count = anim_sound_count, .saved_time = tr.viewDef.time, .saved_world = tr.world,
        .saved_phase = tr.render_phase, .saved_play = ri.PlaySoundAt, .event = { .num_keys = 1, .globalSeqId = (uint32_t)-1 } };
    FOR_LOOP(i, 4) t->rows[i] = row;
    t->rows[0].name = "Dry"; t->rows[0].water = "Wet"; t->rows[0].sound = "DryStep";
    t->rows[1].name = "Wet"; t->rows[1].water = "Wet"; t->rows[1].sound = "WetStep"; t->rows[1].scale = 20;
    t->rows[2].name = "Lost"; t->rows[2].water = "None"; t->rows[2].sound = "DryStep";
    t->rows[3].name = "Mute"; t->rows[3].water = "Wet"; t->rows[3].sound = "NULL";
    FOR_LOOP(i, 9) t->vertices[i] = (war3mapVertex_t){ .level = 2, .accurate_height = 8192, .water = i % 3 > 0,
        .waterlevel = (uint16_t)(0x2000 + lroundf(4 * (40 - R_WaterStyle()->height * TILE_SIZE))) };
    t->map = (war3map_t){ .width = 3, .height = 3, .vertices = t->vertices };
    t->event.node.parent_id = (uint32_t)-1;
    t->mdx = (mdxModel_t){ .events = &t->event, .pivots = &t->pivot, .num_pivots = 1, .num_nodes = 1 };
    t->mdx.nodes[0] = t->mdx.node_list[0] = &t->event.node;
    splat_data_rows = t->rows; splat_data_count = 4;
    anim_sound_rows = stain_sounds; anim_sound_count = 2;
    tr.world = &t->map; tr.render_phase = RENDER_PHASE_SOLID; tr.viewDef.time = 100;
    ri.PlaySoundAt = test_renderer_play_sound;
    R_W3ClearEventSplats(); R_W3ClearEventWarnings();
}

static void stain_test_end(stainTest_t const *t) {
    splat_data_rows = t->saved_rows; splat_data_count = t->saved_count;
    anim_sound_rows = t->saved_sounds; anim_sound_count = t->saved_sound_count;
    tr.world = t->saved_world; tr.render_phase = t->saved_phase; tr.viewDef.time = t->saved_time;
    ri.PlaySoundAt = t->saved_play;
    R_W3ClearEventSplats(); R_W3ClearEventWarnings();
}

/* Cross the key of an SPL event of this row at a place, as a model there does. */
static void stain_add(stainTest_t *t, cstring_t row, vec3_t at) {
    static wc3EventFamily_t const family = { .prefix = "SPL", .kind = WC3_EVENT_SPLAT };
    mat4_t transform;
    Matrix4_identity(&transform);
    transform.v[12] = at.x; transform.v[13] = at.y; transform.v[14] = at.z;
    snprintf(t->event.node.name, sizeof(t->event.node.name), "SPLx%s", row);
    R_W3EmitSplatEvent(&MAKE(wc3EventParams_t, .entity = &t->entity, .model = &t->mdx, .event = &t->event,
                             .transform = &transform, .family = &family), 1);
}

/* The same as the only stain in the world, with nothing heard or drawn before. */
static void stain_leave(stainTest_t *t, cstring_t row, vec3_t at) {
    R_W3ClearEventSplats();
    test_splat_count = test_sound_count = 0; test_sound_path[0] = '\0'; test_splat_level = false; test_splat_z = -1;
    stain_add(t, row, at);
}

/* Ours took the event's own row everywhere and laid it on the lake's bed, without a sound. */
TEST(renderer_game, a_stain_in_water_is_the_row_of_water_on_the_surface) {
    static struct { cstring_t row; vec3_t at; cstring_t left, sound; float z; } const cases[] = {
        { "Dry", { 20, 60, 5 }, "Dry", "Sounds\\dry.wav", 7 },
        { "Dry", { 60, 60, 5 }, "Dry", "Sounds\\dry.wav", 7 }, /* the nearest corner is the dry one */
        { "Dry", { 68, 60, 5 }, "Wet", "Sounds\\wet.wav", 42 },
        { "Dry", { 200, 130, 39.9f }, "Wet", "Sounds\\wet.wav", 42 },
        { "Dry", { 200, 130, 40 }, "Dry", "Sounds\\dry.wav", 42 }, /* on a bridge, or art at a point */
        { "Mute", { 20, 60, 0 }, "Mute", "", 2 },
        { "Mute", { 200, 130, 0 }, "Wet", "Sounds\\wet.wav", 42 },
        { "Wet", { 200, 130, 0 }, "Wet", "Sounds\\wet.wav", 42 },
        { "Lost", { 200, 130, 0 }, NULL, "", 0 }, /* 1.29.2 leaves nothing */
        { "Lost", { 200, 130, 50 }, "Lost", "Sounds\\dry.wav", 52 },
    };
    stainTest_t t;
    stain_test_begin(&t);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        stain_leave(&t, cases[i].row, cases[i].at);
        T_EQ(event_splats[0].active, cases[i].left != NULL);
        T_STREQ(test_sound_path, cases[i].sound);
        T_EQ(test_sound_count, *cases[i].sound ? 1 : 0);
        if (!cases[i].left) continue;
        T_STREQ(event_splats[0].splat_row->name, cases[i].left);
        T_FEQ(event_splats[0].z, cases[i].z, 0.3f); /* a water level is kept in quarters */
        if (*cases[i].sound) T_FEQ(test_sound_origin.z, cases[i].z - WC3_SPLAT_LIFT, 0.3f);
    }
    stain_test_end(&t);
}

/* A table of a map: the row Own names a sheet of one picture, INIT the common one of two lines of four. */
static uint32_t stain_load_table(cstring_t path, slkField_t const *schema, void **rows, uint32_t stride) {
    char table[] = "ID;PWXL;N;E\nB;X6;Y3;D0\n"
                   "C;X1;Y1;K\"Name\"\nC;X2;K\"Dir\"\nC;X3;K\"file\"\nC;X4;K\"Rows\"\nC;X5;K\"Columns\"\nC;X6;K\"Scale\"\n"
                   "C;X1;Y2;K\"Own\"\nC;X2;K\"Imported\"\nC;X3;K\"sheet\"\nC;X4;K1\nC;X5;K1\nC;X6;K8\n"
                   "C;X1;Y3;K\"INIT\"\nC;X2;K\"Splats\"\nC;X3;K\"all\"\nC;X4;K2\nC;X5;K4\nC;X6;K25\nE\n";
    (void)path;
    return Stb_SlkLoadBuffer(table, schema, rows, stride);
}

/* Ours cut a stain out of the sheet that its own row names, by that row's Rows and Columns. 1.29.2 has one sheet for the
 * whole table, the one of the row INIT (#3224, stage s6 of input-splat-water.j). */
TEST(renderer_game, every_stain_is_cut_out_of_the_sheet_of_the_row_init) {
    refImport_t const saved_imports = ri;
    stainTest_t t;
    stain_test_begin(&t);
    splat_data_rows = NULL; splat_data_count = 0; /* loading frees the rows before */
    ri.LoadSlk = stain_load_table; ri.MemAlloc = test_renderer_alloc; ri.MemFree = test_renderer_free;
    R_TestSetTextureLoadResult(&test_splat_texture);
    R_W3LoadSplatData();
    T_EQ(splat_data_count, 2u);
    stain_leave(&t, "Own", (vec3_t){ 20, 60, 5 });
    T_EQ(test_splat_count, 1);
    T_STREQ(R_TestLastTextureLoad(), "Splats\\all.blp");
    T_FEQ(test_splat_uv_maxs.x, 0.25f, 0.0001f); T_FEQ(test_splat_uv_maxs.y, 0.5f, 0.0001f);
    T_FEQ(test_splat_maxs.x - test_splat_mins.x, 16, 0.001f); /* all the rest is the row's own */
    R_TestSetTextureLoadResult(NULL);
    R_W3FreeSplatData();
    ri = saved_imports;
    stain_test_end(&t);
}

/* Of 2400 stains made at once 1.29.2 keeps 898, the younger ones. Ours kept 128, so the prints of an army and the blood of
 * a battle went while they were still fresh. */
TEST(renderer_game, stains_of_an_army_stay) {
    stainTest_t t;
    stain_test_begin(&t);
    stain_leave(&t, "Dry", (vec3_t){ 0 });
    FOR_LOOP(i, 2399) stain_add(&t, "Dry", (vec3_t){ 0 });
    test_splat_count = 0;
    R_W3DrawEventSplats(false);
    T_EQ(test_splat_count, 900);
    FOR_LOOP(i, WC3_EVENT_SPLAT_MAX) T_ASSERT(event_splats[i].serial > 1500);
    stain_test_end(&t);
}

/* A stain lies level at its node. On a bridge it was drawn before the bridge, which hid it. */
TEST(renderer_game, a_stain_in_the_air_is_drawn_after_the_models) {
    stainTest_t t;
    stain_test_begin(&t);
    FOR_LOOP(raised, 2) {
        stain_leave(&t, "Dry", (vec3_t){ 20, 60, raised ? 60 : 1 });
        T_EQ(event_splats[0].raised, raised);
        T_EQ(test_splat_count, raised ? 0 : 1); /* the pass of the raised ones is still to come in this frame */
        test_splat_count = 0;
        R_W3DrawEventSplats(false); T_EQ(test_splat_count, raised ? 0 : 1);
        R_W3DrawEventSplats(true); T_EQ(test_splat_count, raised ? 0 : 1);
        tr.render_phase = RENDER_PHASE_ALPHA;
        R_W3DrawEventSplats(false); T_EQ(test_splat_count, raised ? 0 : 1);
        R_W3DrawEventSplats(true); T_EQ(test_splat_count, 1);
        tr.render_phase = RENDER_PHASE_SOLID;
        T_ASSERT(test_splat_level); T_FEQ(test_splat_z, raised ? 62 : 3, 0.001f);
    }
    stain_test_end(&t);
}

/* The pictures of each phase run through their range as often as the row says; the colour goes once. Read off 1.29.2 at a
 * Lifespan and a Decay of 4 s (input-splat-time.j). */
TEST(renderer_game, pictures_of_a_stain_repeat_while_its_colour_goes_once) {
    static struct { int repeat, picture[8], green[4]; } const cases[] = {
        { 1, { 0, 1, 2, 3, 8, 9, 10, 11 }, { 31, 95, 159, 223 } },
        { 2, { 1, 3, 1, 3, 9, 11, 9, 11 }, { 31, 95, 159, 223 } },
        { 4, { 2, 2, 2, 2, 10, 10, 10, 10 }, { 31, 95, 159, 223 } },
        { 0, { 11, 11, 11, 11, 11, 11, 11, 11 }, { 31, 95, 159, 223 } },
    };
    uint32_t const saved_time = tr.viewDef.time;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) FOR_LOOP(n, 8) {
        wc3SplatData_t row = { .name = "Pool", .rows = 4, .columns = 4, .scale = 8, .lifespan = 4, .decay_time = 4,
            .uv_lifespan_start = 0, .uv_lifespan_end = 3, .uv_decay_start = 8, .uv_decay_end = 11,
            .lifespan_repeat = cases[i].repeat, .decay_repeat = cases[i].repeat, .start_r = 255, .middle_g = 255,
            .end_b = 255, .texture = &test_splat_texture };
        wc3EventSplat_t splat = { .kind = WC3_EVENT_SPLAT_SPLAT, .splat_row = &row, .active = true };
        tr.viewDef.time = 500 + 1000 * n; /* the middle of each second */
        T_ASSERT(R_W3RenderEventSplat(&splat));
        T_EQ(lroundf(test_splat_uv_mins.x * 4) + 4 * lroundf(test_splat_uv_mins.y * 4), cases[i].picture[n]);
        if (n < 4) T_ASSERT(abs(test_splat_color.g - cases[i].green[n]) <= 1);
    }
    tr.viewDef.time = saved_time;
}

/* 1.29.2 never ends a stain whose row has no Lifespan or no Decay, nor an ubersplat without any time; ours showed them for
 * one frame. */
TEST(renderer_game, splats_without_a_time_stay) {
    static struct { float life, decay; bool stays; } const cases[] = { { 0, 0, true }, { 0, 3, true }, { 3, 0, true }, { 3, 3, false } };
    uint32_t const saved_time = tr.viewDef.time;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        wc3SplatData_t row = { .name = "Mark", .rows = 1, .columns = 1, .scale = 8, .lifespan = cases[i].life,
            .decay_time = cases[i].decay, .middle_a = 200, .texture = &test_splat_texture };
        wc3EventSplat_t splat = { .kind = WC3_EVENT_SPLAT_SPLAT, .splat_row = &row, .start_time = 100, .active = true };
        tr.viewDef.time = 100;
        T_ASSERT(R_W3RenderEventSplat(&splat));
        tr.viewDef.time = 60100;
        T_EQ(R_W3RenderEventSplat(&splat), cases[i].stays);
        T_EQ(splat.active, cases[i].stays);
        if (cases[i].stays) T_EQ(test_splat_color.a, 200);
    }
    wc3UberSplatData_t uber_row = { .name = "Mark", .scale = 8, .middle_a = 200, .texture = &test_splat_texture };
    wc3EventSplat_t uber = { .kind = WC3_EVENT_SPLAT_UBER, .uber_row = &uber_row, .start_time = 100, .active = true };
    T_ASSERT(R_W3RenderEventSplat(&uber)); T_ASSERT(uber.active); T_EQ(test_splat_color.a, 200);
    tr.viewDef.time = saved_time;
}
