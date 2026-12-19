/* The ground's shadow grid (r_war3map_shade.c, #3188), read off 1.29.2 with input-shadow-strength.j and
 * input-shadow-anchor.j. Included by test_renderer_model.c, whose GL stubs keep the grid's texels in test_shade. */

/* A building's picture, first row north. Its mark is the faint red texel, not the bright one after it. */
static color32_t const test_shade_building[12] = {
    { 0, 0, 0, 0 },     { 0, 0, 0, 255 }, { 0, 0, 0, 35 },  { 0, 0, 0, 255 },
    { 0, 0, 0, 255 },   { 5, 0, 0, 255 }, { 0, 0, 0, 255 }, { 0, 0, 0, 0 },
    { 255, 0, 0, 0 },   { 0, 0, 0, 255 }, { 0, 0, 0, 0 },   { 0, 0, 0, 0 },
};

static uint8_t test_shade_at(uint32_t x, uint32_t y) { return test_shade[y * TEST_SHADE_SIDE + x].a; }

/* Every texel of the grid against a list of "x y alpha", the rest clear. */
static void test_shade_is(uint32_t const (*cells)[3], uint32_t count) {
    FOR_LOOP(y, TEST_SHADE_SIDE) FOR_LOOP(x, TEST_SHADE_SIDE) {
        uint32_t want = 0;
        FOR_LOOP(i, count) if (cells[i][0] == x && cells[i][1] == y) want = cells[i][2];
        if (test_shade_at(x, y) != want) fprintf(stderr, "cell %u %u: %u, not %u\n", x, y, test_shade_at(x, y), want);
        T_EQ(test_shade_at(x, y), want);
    }
}

/* A building's shadow used to be a decal hung at 0.3 and 0.7 of its picture, darker where it met another shadow. */
TEST(renderer_terrain, building_shadows_darken_the_cells_round_their_mark) {
    war3map_t map = { .width = 9, .height = 9, .center = { -512, -512 } };
    texture_t picture = { .texid = 71, .width = 4, .height = 3 }, plain = { .texid = 72, .width = 4, .height = 3 };
    model_t model = {0};
    renderEntity_t entities[4] = {
        { .model = &model, .shadow = &picture, .origin = { -512 + 10 * 32 + 1, -512 + 12 * 32 + 31 } },
        { .model = &model, .shadow = &picture, .origin = { -512 + 16 * 32, -512 + 5 * 32 } },
        { .model = &model, .shadow = &picture, .origin = { 0, 0 }, .shadow_rect = { 50, 50, 140, 140 } }, /* a unit */
        { .model = &model, .shadow = &picture, .origin = { 0, 0 }, .flags = RF_NO_SHADOW },
    };
    uint8_t baked[TEST_SHADE_SIDE * TEST_SHADE_SIDE] = {0};
    viewDef_t const view = tr.viewDef;
    war3map_t const *world = tr.world;
    texture_t *grid = tr.texture[TEX_TERRAIN_SHADOW];
    refImport_t const saved = ri;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    tr.world = &map; tr.texture[TEX_TERRAIN_SHADOW] = NULL;
    tr.viewDef.entities = entities; tr.viewDef.num_entities = 0;
    test_shade_picture = test_shade_building;
    baked[3 * TEST_SHADE_SIDE + 3] = 1, baked[12 * TEST_SHADE_SIDE + 9] = 64; /* any byte but 0 is dark */

    R_ShadeBaked(baked, TEST_SHADE_SIDE, TEST_SHADE_SIDE);
    static uint32_t const map_alone[][3] = { { 3, 3, 255 }, { 9, 12, 255 } };
    test_shade_is(map_alone, 2);

    /* The second building stands at the seam of two pieces, where a texel is the mean of the cells on both sides. */
    static uint32_t const both[][3] = { { 3, 3, 255 },
        { 10, 13, 255 }, { 12, 13, 255 }, { 9, 12, 255 }, { 10, 12, 255 }, { 11, 12, 255 }, { 10, 11, 255 },
        { 15, 6, 127 }, { 16, 6, 127 }, { 18, 6, 255 }, { 15, 5, 255 }, { 16, 5, 255 }, { 17, 5, 255 },
        { 15, 4, 127 }, { 16, 4, 127 } };
    tr.viewDef.num_entities = 4;
    R_ShadeEntities();
    test_shade_is(both, 15);
    T_ASSERT(R_ShadeTakes(entities) && !R_ShadeTakes(entities + 2));

    uint32_t const updates = test_shade_updates;
    R_ShadeEntities(); /* nothing moved */
    T_EQ(test_shade_updates, updates);
    T_EQ(test_shade_reads, 1); /* one picture, read once */

    entities[3] = entities[0]; /* a second one on the same cells is no darker */
    R_ShadeEntities();
    test_shade_is(both, 15);
    tr.viewDef.num_entities = 2;
    R_ShadeEntities(); /* and leaves the first one's when it goes */
    test_shade_is(both, 15);
    R_ShadeBaked(baked, TEST_SHADE_SIDE, TEST_SHADE_SIDE); /* the map editor's new cells keep them too */
    test_shade_is(both, 15);

    tr.viewDef.num_entities = 0;
    R_ShadeEntities();
    test_shade_is(map_alone, 2);

    static color32_t const unmarked[12] = { { 0, 0, 0, 255 } };
    test_shade_picture = unmarked;
    entities[0].shadow = &plain, tr.viewDef.num_entities = 1;
    R_ShadeEntities(); /* no mark: it stays a decal */
    test_shade_is(map_alone, 2);
    T_ASSERT(!R_ShadeTakes(entities));

    entities[0].shadow = &picture, entities[0].origin = (vec3_t){ -512 + 16, 512 - 16 };
    test_shade_picture = test_shade_building;
    R_ShadeEntities(); /* at the map's corner the rest of it is cut off */
    static uint32_t const corner[][3] = { { 3, 3, 255 }, { 9, 12, 255 }, { 0, 31, 255 }, { 1, 31, 255 }, { 0, 30, 255 } };
    test_shade_is(corner, 5);

    R_ShadeClear();
    test_shade_picture = NULL;
    test_free(tr.texture[TEX_TERRAIN_SHADOW]);
    tr.texture[TEX_TERRAIN_SHADOW] = grid;
    tr.world = world; tr.viewDef = view; ri = saved;
}
