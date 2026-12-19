/* How often a backdrop's border and background repeat, as 1.29.2 builds it (Warcraft III.exe 0x87ac80, #2978). */

/* A quad of the border, by its place. */
static uint32_t backdrop_quad_at(float x, float y) {
    FOR_LOOP(i, backdrop_quad_count)
        if (fabsf(backdrop_quads[i].x - x) < .0001f && fabsf(backdrop_quads[i].y - y) < .0001f) return i;
    return UINT32_MAX;
}

static void backdrop_draw(drawBackdrop_t const *draw) {
    backdrop_quad_count = backdrop_calls = backdrop_opaque_calls = backdrop_batch_verts = 0;
    R_DrawBackdrop(draw);
}

/* A script dialog's stone border at 1024x768: 4.0 stones between the corners, where ours rounded the length over the
 * texture's own height up and drew 3. The side edges begin 0.05 of a corner inside it. */
TEST(renderer_backdrop, border_repeats_once_for_each_corner_size) {
    drawBackdrop_t const draw = {
        .screen = {.1f, .2f, .288f, .216f}, .edge = {.texture = (texture_t const *)1, .color = COLOR32_WHITE},
        .corner = {.flags = 0x1ff, .size = .048f},
    };
    backdrop_draw(&draw);
    T_EQ(backdrop_quad_count, 8u);
    uint32_t const top = backdrop_quad_at(.148f, .2f), left = backdrop_quad_at(.1f, .2f + .95f * .048f);
    T_ASSERT(top < 10 && left < 10);
    if (top >= 10 || left >= 10) return;
    T_FEQ(fabsf(backdrop_uvs[top].h), 4.f, .0001f); /* 0.288 / 0.048 - 2 */
    T_FEQ(backdrop_quads[top].w, .192f, .0001f);
    T_FEQ(fabsf(backdrop_uvs[left].h), 2.5f, .0001f); /* 0.216 / 0.048 - 2: no rounding */
    T_FEQ(backdrop_quads[left].h, .216f - 1.9f * .048f, .0001f);
    T_ASSERT(backdrop_repeat);
}

/* The strip of a top or bottom edge runs from its right end to its left, which shows once a part of it is left over. */
TEST(renderer_backdrop, horizontal_edges_start_at_their_right_end) {
    drawBackdrop_t const draw = {
        .screen = {0, 0, .30f, .2f}, .edge = {.texture = (texture_t const *)1, .color = COLOR32_WHITE},
        .corner = {.flags = 1 << BACKDROP_TOP_EDGE, .size = .04f},
    };
    backdrop_draw(&draw);
    T_EQ(backdrop_quad_count, 1u);
    T_FEQ(backdrop_uvs[0].y, 5.5f, .0001f);
    T_FEQ(backdrop_uvs[0].y + backdrop_uvs[0].h, 0.f, .0001f);
}

/* CinematicTopBorder is 0.0275 high with a corner size of 0.04. Its lower edge keeps its whole height and begins above
 * the frame; clamped to half the frame, the stones were squashed to a thin line. */
TEST(renderer_backdrop, an_edge_taller_than_its_frame_keeps_its_size) {
    drawBackdrop_t const draw = {
        .screen = {0, 0, .8f, .0275f}, .edge = {.texture = (texture_t const *)1, .color = COLOR32_WHITE},
        .corner = {.flags = 1 << BACKDROP_BOTTOM_EDGE, .size = .04f},
    };
    backdrop_draw(&draw);
    T_EQ(backdrop_quad_count, 1u);
    T_FEQ(backdrop_quads[0].y, -.0125f, .00001f);
    T_FEQ(backdrop_quads[0].h, .04f, .00001f);
    T_FEQ(fabsf(backdrop_uvs[0].h), 18.f, .0001f);
}

/* The bars of a cutscene reach past both sides of the window but count their stones and their background from `span`. */
TEST(renderer_backdrop, a_span_counts_the_repeats_in_place_of_the_width) {
    drawBackdrop_t draw = {
        .screen = {-.04f, 0, .88f, .14f}, .edge = {.texture = (texture_t const *)1, .color = COLOR32_WHITE},
        .corner = {.flags = 1 << BACKDROP_TOP_EDGE, .size = .04f}, .span = .84f,
    };
    backdrop_draw(&draw);
    T_FEQ(backdrop_quads[0].x, 0.f, .00001f); T_FEQ(backdrop_quads[0].w, .8f, .00001f);
    T_FEQ(fabsf(backdrop_uvs[0].h), 19.f, .0001f);
    draw.edge.texture = NULL;
    draw.bg.texture = (texture_t const *)1; draw.bg.color = COLOR32_WHITE;
    draw.backgroundSize = .256f; draw.flags = DRAW_TILE;
    backdrop_draw(&draw);
    T_FEQ(backdrop_uv.w, .84f / .256f, .0001f);
    T_FEQ(backdrop_uv.h, .14f / .256f, .0001f);
}

/* Without BackdropBackgroundSize a tiled background repeats once for each corner size (StandardEditBoxBackdropTemplate,
 * the multiboard), not by its texture's size in pixels. That draws the texture far below its size, and the boards'
 * stock one is more see-through in its smaller mips (alpha 153 against 191), so it keeps level 0 like an atlas. */
TEST(renderer_backdrop, background_without_a_size_takes_the_corner_size) {
    drawBackdrop_t const draw = {
        .screen = {0, 0, .2f, .05f}, .bg = {.texture = (texture_t const *)1, .color = COLOR32_WHITE},
        .corner = {.size = .0125f}, .insets = {.005f, .005f, .005f, .005f}, .flags = DRAW_TILE,
    };
    backdrop_draw(&draw);
    T_FEQ(backdrop_uv.w, 16.f, .0001f); T_FEQ(backdrop_uv.h, 4.f, .0001f);
    T_EQ(backdrop_batch_verts, 6u);
    /* An authored size keeps its mips. */
    drawBackdrop_t sized = draw;
    sized.backgroundSize = .256f;
    backdrop_draw(&sized);
    T_EQ(backdrop_batch_verts, 0u);
}
