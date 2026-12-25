/* test_renderer_ground_images.inc - the pictures the game keeps on the ground (renderer/r_ground_images.c, #3164): which
 * pass draws which layer, and how each picture lies. 1.29.2's order was read off tools/parity/probes/input-images.j.
 * Included from test_renderer_game.c, after test_renderer_building_grounds.inc, whose scene these tests use. */

#define RGI_LAYERS 4 // pictures of a scene, one of each groundImageLayer_t

static struct {
    texture_t art[RGI_LAYERS]; /* by layer */
    renderGroundImage_t images[RGI_LAYERS];
    texture_t blob; /* the shadow of a unit */
} rgi;

/* One picture of each layer, given from the top down: the layer decides which pass draws it, not its place. */
static void rgi_begin(uint32_t buildings) {
    grt_begin(buildings);
    FOR_LOOP(i, RGI_LAYERS) {
        uint32_t const layer = RGI_LAYERS - 1 - i;
        rgi.images[i] = MAKE(renderGroundImage_t, .texture = rgi.art + layer, .size = { 64, 32 },
                             .color = COLOR32_WHITE, .flags = layer);
    }
    tr.viewDef.ground_images = rgi.images, tr.viewDef.num_ground_images = RGI_LAYERS;
    test_rect_count = 0;
}

/* The lowest layer lies with the ground, in its light, also where no building stands. */
TEST(renderer_ground_images, the_lowest_is_drawn_with_the_ground) {
    FOR_LOOP(buildings, 2) {
        rgi_begin(buildings);
        test_ground_draw_order = test_last_immediate_splat = 0;
        R_W3DrawGroundTextures();
        T_EQ(test_rect_count, 1u);
        T_ASSERT(test_rects[0].texture == rgi.art + GROUND_IMAGE_TERRAIN);
        T_ASSERT(test_rects[0].shader == R_SPLAT_SHADER(&tr.shader_default));
        T_EQ(test_ring_count ? test_last_immediate_splat : 0, buildings); /* over the building's own ground */
        grt_end();
    }
}

/* The next two lie over the shadows of units and under the units, the topmost over the water. A pass that draws no ground,
 * as the one for the shadow map, draws none. */
TEST(renderer_ground_images, the_others_are_drawn_with_the_units) {
    rgi_begin(1);
    grt.ents[0].shadow = &rgi.blob;
    R_DrawEntities();
    T_EQ(test_rect_count, 3u);
    T_ASSERT(test_rects[0].texture == &rgi.blob);
    T_ASSERT(test_rects[1].texture == rgi.art + GROUND_IMAGE_LOW);
    T_ASSERT(test_rects[2].texture == rgi.art + GROUND_IMAGE_HIGH);
    T_ASSERT(test_rects[2].shader == R_SPLAT_SHADER(&tr.shader_splat));

    test_rect_count = 0;
    R_DrawEntityOverlays();
    T_EQ(test_rect_count, 1u);
    T_ASSERT(test_rects[0].texture == rgi.art + GROUND_IMAGE_TOP);
    T_ASSERT(test_rects[0].shader == R_SPLAT_SHADER(&tr.shader_splat));

    test_rect_count = 0;
    tr.render_phase = RENDER_PHASE_LIGHTS;
    R_DrawEntities();
    T_EQ(test_rect_count, 0u);
    grt_end();
}

/* Those of one layer keep the game's order. One whose picture still loads and one out of sight are left out. */
TEST(renderer_ground_images, a_layer_keeps_the_games_order) {
    mat4_t camera;
    rgi_begin(0);
    FOR_LOOP(i, RGI_LAYERS) rgi.images[i].flags = GROUND_IMAGE_HIGH;
    R_DrawGroundImages(GROUND_IMAGE_HIGH);
    T_EQ(test_rect_count, RGI_LAYERS);
    FOR_LOOP(i, RGI_LAYERS) T_ASSERT(test_rects[i].texture == rgi.images[i].texture);

    rgi.images[1].texture = NULL;
    rgi.images[2].origin.x = 600; /* 300 past the right edge */
    Matrix4_ortho(&camera, -300, 300, -300, 300, -5000, 5000);
    Frustum_Calculate(&camera, &tr.viewDef.frustum);
    tr.viewDef.rdflags = 0;
    test_rect_count = 0;
    R_DrawGroundImages(GROUND_IMAGE_HIGH);
    T_EQ(test_rect_count, 2u);
    T_ASSERT(test_rects[0].texture == rgi.images[0].texture);
    T_ASSERT(test_rects[1].texture == rgi.images[3].texture);
    grt_end();
}

/* What a picture's flags ask of the splat: on the bed, on the surface, as see-through as the water, or flat in the air. */
TEST(renderer_ground_images, flags_say_what_it_follows) {
    static struct { uint32_t flags; splatOver_t over; bool level, additive; } const cases[] = {
        { 0, SPLAT_OVER_GROUND, false, false },
        { GROUND_IMAGE_WATER_ALPHA, SPLAT_OVER_GROUND, false, false },
        { GROUND_IMAGE_SURFACE, SPLAT_OVER_SURFACE, false, false },
        { GROUND_IMAGE_SURFACE | GROUND_IMAGE_WATER_ALPHA, SPLAT_OVER_CLEAR_SURFACE, false, false },
        { GROUND_IMAGE_FLAT, SPLAT_OVER_GROUND, true, false },
        { GROUND_IMAGE_ADDITIVE, SPLAT_OVER_GROUND, false, true },
    };
    rgi_begin(0);
    tr.viewDef.num_ground_images = 1;
    rgi.images[0].origin = MAKE(vec3_t, 10, 20, 300);
    rgi.images[0].color = MAKE(color32_t, 200, 100, 50, 128);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        rgi.images[0].flags = GROUND_IMAGE_TOP | cases[i].flags;
        test_rect_count = 0;
        R_DrawGroundImages(GROUND_IMAGE_TOP);
        T_EQ(test_rect_count, 1u);
        T_EQ(test_rects[0].over, cases[i].over);
        T_EQ(test_rects[0].level, cases[i].level);
        T_EQ(test_rects[0].additive, cases[i].additive);
        T_FEQ(test_rects[0].z, 300, 0);
        T_EQ(test_rects[0].color.r, 200); T_EQ(test_rects[0].color.a, 128);
        T_FEQ(test_splat_mins.x, 10, 0); T_FEQ(test_splat_mins.y, 20, 0);
        T_FEQ(test_splat_maxs.x, 74, 0); T_FEQ(test_splat_maxs.y, 52, 0);
    }
    grt_end();
}
