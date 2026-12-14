/* #1206. 1.29.2 at 800x600 on a square map: the picture covers columns 9..148 and rows 455..593. An outline edge
 * past the picture is not drawn and the sides stop at its border; a view wider than the picture is the picture's size
 * around the target, with its left and bottom lines on the first column and the last row (#1199). */
static rect_t const mme_frame = { 9, 455, 140, 138 };

TEST(renderer_minimap, outline_draws_no_edge_past_the_picture) {
    vec2_t ends[8];
    /* camera at the left camera bound: retail's rows run from x=9 to the right line at x=41, no line at x=9 */
    T_EQ(R_MinimapOutlineEdges(&mme_frame, &(rect_t){ -2, 511, 43, 25 }, ends), 6u);
    T_FEQ(ends[0].x, 9, 0.01f);
    T_FEQ(ends[1].x, 41, 0.01f);
    T_FEQ(ends[2].x, 41, 0.01f);
    /* past the top: two sides from the picture's first row down to the bottom line */
    T_EQ(R_MinimapOutlineEdges(&mme_frame, &(rect_t){ 57, 440, 43, 32 }, ends), 6u);
    T_FEQ(ends[0].y, 455, 0.01f);
    T_FEQ(ends[1].y, 472, 0.01f);
    /* the whole picture: left and bottom lines only, as #1199's x=9 and y=593 */
    T_EQ(R_MinimapOutlineEdges(&mme_frame, &mme_frame, ends), 4u);
    T_FEQ(ends[0].x, 9, 0.01f);
    T_FEQ(ends[3].y, 593, 0.01f);
    T_EQ(R_MinimapOutlineEdges(&mme_frame, &(rect_t){ 57, 511, 43, 25 }, ends), 8u);
}

/* Retail 10000 away over the whole world: at its centre the lines sit on x=9 and y=593; 1500 left and 800 up only
 * the true right and bottom lines show, at x=139 and y=591. Here a view about 160x150 pixels, centred and moved by
 * as many pixels as retail's. */
static bool mme_bounds(float x, float y, rect_t *box) {
    line3_t rays[4];
    tr.viewDef.target = (vec3_t){ x, y, 74 };
    outline_rays(rays, 3000, 50000, false);
    FOR_LOOP(i, 4) rays[i].a.x += x, rays[i].b.x += x, rays[i].a.y += y, rays[i].b.y += y;
    tr.viewDef.camerastate[0].eye.x += x, tr.viewDef.camerastate[0].eye.y += y;
    return R_MinimapCameraBounds(&mme_frame, rays, box);
}

TEST(renderer_minimap, outline_is_clamped_only_on_an_axis_it_covers) {
    struct render_globals saved = tr;
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    rect_t box;
    tr.world = &map;
    tr.viewDef.minimapWorld = MAKE(rect_t, -2297.5f, -1009, 4595, 2018);
    tr.minimapRect = mme_frame;
    T_ASSERT(mme_bounds(-840, 197, &box));
    T_ASSERT(box.x < 9 && box.x + box.w < 149 && box.y < 455 && box.y + box.h < 593);
    T_FEQ(box.x + box.w * 0.5f, 9 + 1457.5f * 140 / 4595, 0.01f);
    T_FEQ(box.y + box.h * 0.5f, 593 - 1206 * 138.0f / 2018, 0.01f);
    T_ASSERT(box.w > 140 && box.h > 138);
    T_ASSERT(mme_bounds(0, 0, &box));
    T_FEQ(box.x, 9, 0.01f);
    T_FEQ(box.w, 140, 0.01f);
    T_FEQ(box.y, 455, 0.01f);
    T_FEQ(box.h, 138, 0.01f);
    tr = saved;
}
