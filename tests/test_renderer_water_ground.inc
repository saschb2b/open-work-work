/* Ground, cliffs and shadows where there is water (#3130), read off 1.29.2 with input-water-depths.j and
 * input-water-cliffs.j. */

/* TerrainArt\\Water.slk with the stock surface height and an opacity of 50 at 10 units of depth and 250 from 72 on. */
static uint32_t test_ground_water_slk(cstring_t filename, slkField_t const *schema, void **dest, uint32_t row_stride) {
    static char const slk[] = "ID;PWXL;N;E\nB;X8;Y2;D0\nC;Y1;X1;K\"waterID\"\nC;Y1;X2;K\"height\"\n"
        "C;Y1;X3;K\"texFile\"\nC;Y1;X4;K\"numTex\"\nC;Y1;X5;K\"Smin_A\"\nC;Y1;X6;K\"Smax_A\"\nC;Y1;X7;K\"Dmin_A\"\n"
        "C;Y1;X8;K\"Dmax_A\"\nC;Y2;X1;K\"LSha\"\nC;Y2;X2;K-0.7\nC;Y2;X3;K\"TestWater\"\nC;Y2;X4;K1\nC;Y2;X5;K50\n"
        "C;Y2;X6;K150\nC;Y2;X7;K200\nC;Y2;X8;K250\n";
    (void)filename;
    return Stb_SlkLoadBuffer(slk, schema, dest, row_stride);
}

/* A vertex of flat ground at 0 with the surface this far above it. */
static war3mapVertex_t test_bed(float depth, bool wet) {
    return (war3mapVertex_t){ .level = 2, .accurate_height = 8192, .water = wet,
        .waterlevel = (uint16_t)(0x2000 + lroundf(4 * (depth + 0.7f * TILE_SIZE))) };
}

static texture_t test_water_art = { .width = 256, .height = 256 };

static refImport_t test_ground_water_begin(void) {
    refImport_t const saved = ri;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free; ri.LoadSlk = test_ground_water_slk;
    R_TestSetTextureLoadResult(&test_water_art);
    R_LoadWaterStyle('L');
    T_FEQ(R_WaterStyle()->height, -0.7f, 0.0001f);
    return saved;
}

static void test_ground_water_end(refImport_t const *saved) {
    R_LoadWaterStyle('?'); /* No row: the style returns to zero for the tests after this one. */
    R_TestSetTextureLoadResult(NULL);
    ri = *saved;
}

/* The ground and the cliffs used to darken with the depth below the level in their vertices, also without water. */
TEST(renderer_terrain, ground_and_cliffs_below_a_water_level_keep_their_colour) {
    war3mapVertex_t verts[25];
    war3map_t map = { .width = 5, .height = 5, .vertices = verts };
    vec3_t pos[] = {{-128,0,128}, {-128,256,0}, {0,256,0}}, norm[] = {{1,0,0}, {1,0,0}, {1,0,0}};
    vec2_t uv[3] = {0}; short tris[] = {0,1,2};
    mdxGeoset_t geo = { .num_vertices = 3, .num_triangles = 3,
        .vertices = pos, .normals = norm, .texcoord = uv, .triangles = tris };
    mdxModel_t mdx = { .geosets = &geo, .bounds.box = { .min = {-128,0,0}, .max = {0,256,128} } };
    cliffData_t data = { .cliff = 1, .rampModelDir = "CityCliffTrans", .cliffModelDir = "CityCliffs" };
    refImport_t const saved = test_ground_water_begin();
    reset_registry(); R_SetMapAssetScope(NULL);
    FOR_LOOP(wet, 2) {
        FOR_LOOP(i, 25) verts[i] = test_bed(40.0f + 12.0f * i, wet), verts[i].cliff = 1, verts[i].level = 5;
        verts[6].level = verts[11].level = 6;
        tr.world = &map; cliff_model = &mdx;
        ground_current_vertex = ground_vertex_buffer;
        R_MakeTile(&map, 2, 1, 0, &test_water_art);
        T_EQ(ground_current_vertex - ground_vertex_buffer, 6);
        cliff_bake.num_vertices = 0;
        R_MakeCliff(&map, 1, 1, &data);
        T_EQ(cliff_bake.num_vertices, 3);
        FOR_LOOP(i, 9) {
            color32_t const c = i < 6 ? ground_vertex_buffer[i].color : cliff_bake.vertices[i - 6].color;
            T_EQ(c.r, 255); T_EQ(c.g, 255); T_EQ(c.b, 255); T_EQ(c.a, 255);
        }
        ground_current_vertex = NULL; cliff_model = NULL; tr.world = NULL;
        R_ResetCliffCache(); R_FinishCliffs();
    }
    test_ground_water_end(&saved);
}

/* Four cells from deep water (opacity 250) over a shallow (50) to dry ground that keeps a level above it. */
TEST(renderer_terrain, shadow_lies_on_the_water_as_strong_as_the_water_is_opaque) {
    static float const depth[5] = { 100, 100, 10, 100, 100 }, opaque[5] = { 250, 250, 50, 0, 0 };
    war3mapVertex_t verts[15];
    war3map_t map = { .width = 5, .height = 3, .vertices = verts };
    viewDef_t const view = tr.viewDef;
    war3map_t const *world = tr.world;
    buffer_t temp = { .vao = 11, .vbo = 12 }, *buffer = tr.buffer[RBUF_TEMP1];
    splat_shader_t shader = {0};
    texture_t texture = { .width = 9, .height = 5 };
    vec2_t const mins = { 32, 32 }, maxs = { 480, 224 }, dry_mins = { 390, 32 }, uv0 = { 0, 0 }, uv1 = { 1, 1 };
    rectSplatParams_t shadow = { .mins = &mins, .maxs = &maxs, .uv_mins = &uv0, .uv_maxs = &uv1, .texture = &texture,
        .shader = &shader, .color = { 0, 0, 0, 128 } };
    refImport_t const saved = test_ground_water_begin();
    FOR_LOOP(i, 15) verts[i] = test_bed(depth[i % 5], i % 5 < 3);
    tr.world = &map; tr.buffer[RBUF_TEMP1] = &temp; tr.viewDef.rdflags = 0;
    memset(&splat_submit, 0, sizeof(splat_submit));

    R_LaySplatOnWater(&shadow);
    T_EQ(splat_submit.draws, 0); /* it waits for the water */
    R_DrawSplatsOnWater();
    T_EQ(splat_submit.draws, 1);
    T_ASSERT(splat_submit.results[0].texture == &texture);
    float area = 0;
    for (uint32_t i = 0; i + 2 < splat_submit.results[0].count; i += 3) {
        vertex_t const *v = splat_submit.results[0].vertices + i;
        area += fabsf((v[1].position.x - v[0].position.x) * (v[2].position.y - v[0].position.y) -
                      (v[2].position.x - v[0].position.x) * (v[1].position.y - v[0].position.y)) / 2;
        FOR_LOOP(k, 3) {
            uint32_t const cell = MIN(3, (uint32_t)(v[k].position.x / TILE_SIZE));
            float const t = v[k].position.x / TILE_SIZE - cell;
            T_ASSERT(v[k].position.x <= 3 * TILE_SIZE); /* no water, no second shadow */
            T_FEQ(v[k].position.z, LerpNumber(depth[cell], depth[cell + 1], t), 0.5f);
            T_FEQ(v[k].color.a, 128 * LerpNumber(opaque[cell], opaque[cell + 1], t) / 255, 1.01f);
            T_FEQ(v[k].texcoord.x, (v[k].position.x - mins.x) / (maxs.x - mins.x), 0.0001f);
            T_FEQ(v[k].texcoord.y, 1 - (v[k].position.y - mins.y) / (maxs.y - mins.y), 0.0001f);
        }
    }
    T_FEQ(area, (3 * TILE_SIZE - mins.x) * (maxs.y - mins.y), 1.0f);

    R_DrawSplatsOnWater(); /* drawn once */
    shadow.mins = &dry_mins;
    R_LaySplatOnWater(&shadow), R_DrawSplatsOnWater(); /* on dry ground alone */
    shadow.mins = &mins;
    tr.viewDef.rdflags = RDF_NOWORLDMODEL;
    R_LaySplatOnWater(&shadow); /* a portrait has no water to wait for */
    tr.viewDef.rdflags = 0;
    R_DrawSplatsOnWater();
    T_EQ(splat_submit.draws, 1);

    R_ResetWaterSplats();
    ground_current_vertex = NULL;
    tr.world = world; tr.buffer[RBUF_TEMP1] = buffer; tr.viewDef = view;
    test_ground_water_end(&saved);
}

/* A picture on the surface (#3164): on the water where there is some and on the ground beside it, one whole rectangle. In
 * 1.29.2 it is full everywhere, or as see-through as the water is there and full on the shore (input-images.j). The cells
 * go from deep water over a shallow to a shore that comes out of the water. */
TEST(renderer_terrain, picture_on_the_surface_covers_water_and_shore) {
    static float const depth[5] = { 100, 100, 10, -20, -60 };
    static struct { splatOver_t over; float opaque[5]; } const cases[] = {
        { SPLAT_OVER_SURFACE, { 255, 255, 255, 255, 255 } },
        { SPLAT_OVER_CLEAR_SURFACE, { 250, 250, 50, 255, 255 } },
    };
    war3mapVertex_t verts[15];
    war3map_t map = { .width = 5, .height = 3, .vertices = verts };
    viewDef_t const view = tr.viewDef;
    war3map_t const *world = tr.world;
    buffer_t temp = { .vao = 11, .vbo = 12 }, *buffer = tr.buffer[RBUF_TEMP1];
    splat_shader_t shader = {0};
    texture_t texture = { .width = 9, .height = 5 };
    vec2_t const mins = { 32, 32 }, maxs = { 480, 224 }, uv0 = { 0, 0 }, uv1 = { 1, 1 };
    refImport_t const saved = test_ground_water_begin();
    FOR_LOOP(i, 15) verts[i] = test_bed(depth[i % 5], i % 5 < 3);
    tr.world = &map; tr.buffer[RBUF_TEMP1] = &temp; tr.viewDef.rdflags = 0;
    FOR_LOOP(n, sizeof(cases) / sizeof(*cases)) {
        float area = 0;
        memset(&splat_submit, 0, sizeof(splat_submit));
        R_TestProductionRenderRectSplatUV(&MAKE(rectSplatParams_t, .mins = &mins, .maxs = &maxs, .uv_mins = &uv0,
            .uv_maxs = &uv1, .texture = &texture, .shader = &shader, .color = { 0, 0, 0, 128 }, .over = cases[n].over));
        T_EQ(splat_submit.draws, 1);
        T_ASSERT(splat_submit.results[0].count <= SPLAT_TEST_VERTEX_CAPTURE);
        for (uint32_t i = 0; i + 2 < splat_submit.results[0].count; i += 3) {
            vertex_t const *v = splat_submit.results[0].vertices + i;
            area += fabsf((v[1].position.x - v[0].position.x) * (v[2].position.y - v[0].position.y) -
                          (v[2].position.x - v[0].position.x) * (v[1].position.y - v[0].position.y)) / 2;
            FOR_LOOP(k, 3) {
                uint32_t const cell = MIN(3, (uint32_t)(v[k].position.x / TILE_SIZE));
                float const t = v[k].position.x / TILE_SIZE - cell, *opaque = cases[n].opaque;
                T_FEQ(v[k].position.z, LerpNumber(MAX(0, depth[cell]), MAX(0, depth[cell + 1]), t), 0.5f);
                T_FEQ(v[k].color.a, 128 * LerpNumber(opaque[cell], opaque[cell + 1], t) / 255, 1.01f);
                T_FEQ(v[k].texcoord.x, (v[k].position.x - mins.x) / (maxs.x - mins.x), 0.0001f);
            }
        }
        T_FEQ(area, (maxs.x - mins.x) * (maxs.y - mins.y), 1.0f);
    }

    /* A cliff in the water has no square of its own: the picture stays level with the water there. */
    FOR_LOOP(i, 15) verts[i] = test_bed(100, true), verts[i].level = i % 5 < 2 ? 2 : 3;
    memset(&splat_submit, 0, sizeof(splat_submit));
    R_TestProductionRenderRectSplatUV(&MAKE(rectSplatParams_t, .mins = &(vec2_t){ 128, 0 }, .maxs = &(vec2_t){ 256, 128 },
        .uv_mins = &uv0, .uv_maxs = &uv1, .texture = &texture, .shader = &shader, .color = COLOR32_WHITE, .over = SPLAT_OVER_SURFACE));
    T_EQ(splat_submit.draws, 1);
    T_EQ(splat_submit.results[0].count, 6u);
    FOR_LOOP(i, 6) T_FEQ(splat_submit.results[0].vertices[i].position.z, 100, 0.5f);

    ground_current_vertex = NULL;
    tr.world = world; tr.buffer[RBUF_TEMP1] = buffer; tr.viewDef = view;
    test_ground_water_end(&saved);
}
