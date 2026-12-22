/* test_renderer_marks.inc — the broken rings of other players' marks (renderer/r_marks.c). The splat stubs above note
 * every ring of a pass in test_rings. What the program makes of them on a real driver: test_mark_pixels.inc.
 * Included from test_renderer_game.c. */

static MARK_COVER /* the text the program is built from, read as C here */

#define MARK_TEST_OWN (61.0f / 64) // share of the radius; where the line of 1.29.2's three own ring pictures ends

/* Radii of the smallest and the largest things 1.29.2 lets a player select and of some between, for each of the own
 * ring's three pictures (up to 100, up to 300 and more across). */
static float const mark_sizes[] = { 27, 36, 50, 72, 108, 150, 180, 227, 306 };
static color32_t const mark_colors[] = { { 255, 3, 3, 255 }, { 28, 230, 185, 255 }, { 254, 186, 14, 255 } };

static void marks_draw(viewDef_t view) {
    viewDef_t const saved = tr.viewDef;
    test_ring_count = 0;
    tr.viewDef = view;
    R_DrawEntityOverlays();
    tr.viewDef = saved;
}

TEST(renderer_marks, each_mark_is_a_ring_outside_the_last) {
    renderMark_t const marks[] = { { 0, 0, mark_colors[0] }, { 0, 1, mark_colors[1] }, { 0, 2, mark_colors[2] } };
    float const reach = (MARK_LINE + MARK_SOFT) / 2; /* of a line, with its soft edge */
    model_t model = { 0 };
    FOR_LOOP(i, sizeof(mark_sizes) / sizeof(*mark_sizes)) {
        renderEntity_t entity = { .origin = { 64, 96, 128 }, .model = &model, .flags = RF_SELECTED, .radius = mark_sizes[i] };
        float edge = mark_sizes[i] * MARK_TEST_OWN, soft = mark_sizes[i] / 64; /* the own ring's edge is a texel wide */
        marks_draw((viewDef_t){ .entities = &entity, .num_entities = 1, .marks = marks, .num_marks = 3, .rdflags = RDF_NOFRUSTUMCULL });
        T_EQ(test_ring_count, 4);
        T_FEQ(test_rings[0].half, mark_sizes[i], 0); T_FEQ(test_rings[0].ring.x, 0, 0); /* the own ring, as before */
        for (uint32_t j = 1; j < 4 && j < test_ring_count; j++) {
            testRing_t const *ring = test_rings + j;
            T_ASSERT(!memcmp(&ring->color, mark_colors + j - 1, sizeof(ring->color)));
            T_FEQ(ring->at.x, 64, 0); T_FEQ(ring->at.y, 96, 0);
            T_ASSERT(ring->ring.x - reach > edge + soft + 1); /* a gap to be seen... */
            T_ASSERT(ring->ring.x - reach < edge + soft + 5); /* ...and no more: the rings of one entity belong together */
            edge = ring->ring.x + reach, soft = 0;
            T_ASSERT(ring->half > edge);
            T_FEQ(ring->ring.z, ring->half * 2, 0.001f); /* the program knows the size of the square it fills */
        }
    }
    R_ShutdownMarks();
}

TEST(renderer_marks, marks_come_after_every_own_ring_in_their_order) {
    model_t model = { 0 };
    renderEntity_t entities[] = {
        { .origin = { 0, 0, 0 }, .model = &model, .flags = RF_SELECTED, .radius = 36 },
        { .origin = { 90, 0, 0 }, .model = &model, .radius = 180 },
        { .origin = { 500, 0, 0 }, .model = &model, .flags = RF_SELECTED, .radius = 36 },
    };
    renderMark_t const marks[] = { { 2, 0, mark_colors[0] }, { 1, 0, mark_colors[0] }, { 2, 1, mark_colors[1] } };
    float const want[] = { 0, 500, 500, 90, 500 };
    marks_draw((viewDef_t){ .entities = entities, .num_entities = 3, .marks = marks, .num_marks = 3, .rdflags = RDF_NOFRUSTUMCULL });
    T_EQ(test_ring_count, 5);
    FOR_LOOP(i, 5) T_FEQ(test_rings[i].at.x, want[i], 0);
    FOR_LOOP(i, 5) T_EQ(test_rings[i].ring.x > 0, i > 1);
    T_ASSERT(test_rings[4].half > test_rings[2].half);
    R_ShutdownMarks();
}

/* On the ground, on water, under a flyer and on a bridge. */
TEST(renderer_marks, a_mark_lies_as_high_as_the_own_ring) {
    static struct { uint32_t flags; float height, z; bool flat; } const cases[] = {
        { 0, 0, 0, false },
        { RF_SELECTION_CIRCLE_ON_WATER, 8, 101, true },
        { RF_RING_ALOFT, 240, 331, true },
        { RF_GROUND_CONFORM, 8, 78, true },
    };
    model_t bridge = { 0 }, model = { 0 };
    renderMark_t const marks[] = { { 1, 0, mark_colors[0] }, { 1, 1, mark_colors[1] } };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        renderEntity_t entities[] = {
            { .origin = { 64, 96, 40 }, .model = &bridge, .flags = RF_GROUND_SURFACE },
            { .origin = { 64, 96, 100 + cases[i].height }, .model = &model, .flags = RF_SELECTED | cases[i].flags,
              .radius = 36, .ground_offset = cases[i].height },
        };
        viewDef_t view = { .entities = entities, .num_entities = 2, .marks = marks, .num_marks = 2, .rdflags = RDF_NOFRUSTUMCULL };
        if (cases[i].flags & RF_GROUND_CONFORM) {
            entities[1].origin.z = 0;
            test_walkable_hit_z = 77;
            R_ConformGroundSurfaces(&view);
        }
        marks_draw(view);
        T_EQ(test_ring_count, 3);
        FOR_LOOP(j, 3) {
            T_EQ(test_rings[j].flat, cases[i].flat);
            T_FEQ(test_rings[j].z, cases[i].z, 0.001f);
            T_FEQ(test_rings[j].at.x, 64, 0); T_FEQ(test_rings[j].at.y, 96, 0);
        }
    }
    R_ShutdownMarks();
}

TEST(renderer_marks, what_shows_no_ring_shows_no_marks) {
    model_t model = { 0 };
    renderEntity_t entities[] = {
        { .model = &model, .flags = RF_HIDDEN, .radius = 36 },
        { .radius = 36 },
        { .model = &model },
    };
    renderMark_t const marks[] = { { 0, 0, mark_colors[0] }, { 1, 0, mark_colors[0] }, { 2, 0, mark_colors[0] } };
    marks_draw((viewDef_t){ .entities = entities, .num_entities = 3, .marks = marks, .num_marks = 3, .rdflags = RDF_NOFRUSTUMCULL });
    T_EQ(test_ring_count, 0);
    entities[0].flags = 0, entities[1].model = &model, entities[2].radius = 36;
    marks_draw((viewDef_t){ .entities = entities, .num_entities = 3, .marks = marks, .num_marks = 3, .rdflags = RDF_NOFRUSTUMCULL });
    T_EQ(test_ring_count, 3);
    R_ShutdownMarks();
}

/* Most of an ally's units are elsewhere on the map. A ring that reaches into the view is drawn though its entity stands
 * outside. */
TEST(renderer_marks, a_mark_out_of_view_is_not_drawn) {
    model_t model = { 0 };
    renderEntity_t entities[] = {
        { .origin = { 0, 0, 0 }, .model = &model, .radius = 36 },
        { .origin = { 530, 0, 0 }, .model = &model, .radius = 36 },
        { .origin = { 0, -600, 0 }, .model = &model, .radius = 36 },
    };
    renderMark_t const marks[] = { { 2, 0, mark_colors[0] }, { 1, 0, mark_colors[0] }, { 0, 0, mark_colors[0] } };
    viewDef_t view = { .entities = entities, .num_entities = 3, .marks = marks, .num_marks = 3 };
    mat4_t matrix;
    Matrix4_ortho(&matrix, -500, 500, -500, 500, -10000, 10000);
    Frustum_Calculate(&matrix, &view.frustum);
    marks_draw(view);
    T_EQ(test_ring_count, 2);
    T_FEQ(test_rings[0].at.x, 530, 0); T_FEQ(test_rings[1].at.x, 0, 0);
    R_ShutdownMarks();
}

TEST(renderer_marks, the_program_waits_for_the_first_mark) {
    model_t model = { 0 };
    renderEntity_t entity = { .model = &model, .flags = RF_SELECTED, .radius = 36 };
    renderMark_t const mark = { 0, 0, mark_colors[0] };
    R_ShutdownMarks();
    marks_draw((viewDef_t){ .entities = &entity, .num_entities = 1, .rdflags = RDF_NOFRUSTUMCULL });
    T_EQ(test_ring_count, 1);
    T_EQ(mark_shader.prog.progid, 0);
    marks_draw((viewDef_t){ .entities = &entity, .num_entities = 1, .marks = &mark, .num_marks = 1, .rdflags = RDF_NOFRUSTUMCULL });
    T_NE(mark_shader.prog.progid, 0);
    R_ShutdownMarks();
    T_EQ(mark_shader.prog.progid, 0);
}

TEST(renderer_marks, a_mark_takes_the_own_rings_fog) {
    spriteState_t const saved = tr.shader_splat.state;
    model_t model = { 0 };
    renderEntity_t entity = { .model = &model, .radius = 36 };
    renderMark_t const mark = { 0, 0, mark_colors[0] };
    tr.shader_splat.state.fogEnable = true, tr.shader_splat.state.fogColor = (vec3_t){ 1, 0.5f, 0.25f };
    tr.shader_splat.state.fogParams = (vec4_t){ 1, 2, 3, 1 }, tr.shader_splat.state.scene.mode = LIGHTING_ENHANCED;
    marks_draw((viewDef_t){ .entities = &entity, .num_entities = 1, .marks = &mark, .num_marks = 1, .rdflags = RDF_NOFRUSTUMCULL });
    T_ASSERT(mark_shader.state.base.fogEnable);
    T_FEQ(mark_shader.state.base.fogColor.y, 0.5f, 0); T_FEQ(mark_shader.state.base.fogParams.z, 3, 0);
    T_EQ(mark_shader.state.base.scene.mode, LIGHTING_ENHANCED);
    tr.shader_splat.state = saved;
    R_ShutdownMarks();
}

/* Once round the middle of the line, from the middle of the first gap, in steps of a twentieth of a unit: every dash
 * and every gap has the same length, the last one ends where the first began, and a large ring has more of them, not
 * longer ones. */
TEST(renderer_marks, dashes_keep_their_length_and_close_the_ring) {
    FOR_LOOP(i, sizeof(mark_sizes) / sizeof(*mark_sizes)) FOR_LOOP(j, 3) {
        vec3_t const ring = R_MarkRing(mark_sizes[i], j);
        float const length = 2 * (float)M_PI * ring.x, span = MARK_SOFT * ring.y / MAX(length, 1);
        uint32_t const steps = (uint32_t)(length * 20);
        uint32_t count[2] = { 0 }, longest[2] = { 0 }, shortest[2] = { UINT32_MAX, UINT32_MAX }, run = 0; /* gaps, dashes */
        bool drawn = false;
        FOR_LOOP(k, steps + 1) {
            bool const now = k < steps && mark_cover(0, MARK_SOFT, (1 + MARK_SHARE) / 2 + ring.y * k / steps, span) > 0.5f;
            if (now != drawn) {
                if (count[0]) longest[drawn] = MAX(longest[drawn], run), shortest[drawn] = MIN(shortest[drawn], run);
                count[drawn]++, run = 0;
            }
            drawn = now, run++;
        }
        T_ASSERT(ring.y >= 3); T_FEQ(ring.y, roundf(ring.y), 0);
        T_EQ(count[1], (uint32_t)ring.y); T_EQ(count[0], count[1]); /* the walk ends inside the gap it began in */
        T_FEQ(longest[1] / 20.0f, 14, 1.2f); T_FEQ(shortest[1] / 20.0f, longest[1] / 20.0f, 0.11f);
        T_FEQ(longest[0] / 20.0f, 9, 0.8f); T_FEQ(shortest[0] / 20.0f, longest[0] / 20.0f, 0.11f);
    }
    T_ASSERT(R_MarkRing(227, 0).y > 5 * R_MarkRing(36, 0).y);
}

TEST(renderer_marks, a_line_is_four_units_wide_with_soft_edges_and_clear_of_the_square) {
    float const dash = MARK_SHARE / 2, gap = (1 + MARK_SHARE) / 2, span = 0.05f;
    T_FEQ(mark_cover(0, MARK_SOFT, dash, span), 1, 0.001f);
    T_FEQ(mark_cover(2, MARK_SOFT, dash, span), 0.5f, 0.001f); T_FEQ(mark_cover(-2, MARK_SOFT, dash, span), 0.5f, 0.001f);
    T_FEQ(mark_cover(2 + MARK_SOFT, MARK_SOFT, dash, span), 0, 0); T_FEQ(mark_cover(0, MARK_SOFT, gap, span), 0, 0.001f);
    FOR_LOOP(i, sizeof(mark_sizes) / sizeof(*mark_sizes)) {
        vec3_t const ring = R_MarkRing(mark_sizes[i], i % 3);
        /* Not even where a pixel is 6 units wide, more than the game's camera ever shows, is a ring cut off. */
        T_ASSERT(ring.z > 2 * ring.x);
        for (float wide = MARK_SOFT; wide <= 6; wide += 0.5f) T_FEQ(mark_cover(ring.z / 2 - ring.x, wide, dash, span), 0, 0);
    }
}

/* What a dash gives to all pixels together is its area, whatever the size of a pixel and wherever its middle falls, so
 * that a ring neither flickers while the camera moves nor fades early; and pixels that take in whole dashes make an
 * even line. The pixels: units across the line, and dashes with their gaps along it. */
TEST(renderer_marks, small_on_screen_a_ring_keeps_its_strength) {
    static float const pixels[][2] = { { MARK_SOFT, 0.05f }, { 3, 0.2f }, { 7, 0.5f }, { 5, 1 }, { 12, 1.7f }, { 30, 4.3f } };
    FOR_LOOP(i, sizeof(pixels) / sizeof(*pixels)) FOR_LOOP(shift, 4) {
        float const wide = pixels[i][0], span = pixels[i][1];
        float sum = 0, least = 1, most = 0;
        FOR_LOOP(x, 9) FOR_LOOP(y, 400) {
            float const cover = mark_cover(((int)x - 4 + shift / 4.0f) * wide, wide, (y + shift / 4.0f) * span, span);
            sum += cover * wide / 400;
            if (x == 4 && !shift) least = MIN(least, cover), most = MAX(most, cover);
        }
        T_FEQ(sum, MARK_LINE * MARK_SHARE, 0.1f);
        if (!shift && span >= 1) T_ASSERT((most - least) / MIN(1, MARK_LINE / wide) < 0.4f / span);
    }
}
