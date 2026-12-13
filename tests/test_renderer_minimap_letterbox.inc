/* #1199. The 2:1 area occupies the middle half of the 800x600 console picture.
 * The viewport spans more than the playable height in both scenes. */
TEST(renderer_minimap, outline_clips_to_the_picture_beyond_the_playable_band) {
    struct render_globals saved = tr;
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    tr.world = &map;
    tr.viewDef.target = (vec3_t){ 0, 0, 74 };
    rect_t const frame = { 9, 455, 140, 138 };
    tr.minimapRect = MAKE(rect_t, 9, 489.5f, 140, 69);
    tr.hasMinimap = true;
    line3_t rays[4];
    rect_t box;
    outline_rays(rays, 1650, 5000, false);
    FOR_LOOP(i, 4) {
        rays[i].a.x *= 0.75f;
        rays[i].b.x *= 0.75f;
    }
    tr.viewDef.minimapWorld = MAKE(rect_t, -512, -256, 1024, 512);
    T_ASSERT(R_MinimapCameraBounds(&frame, rays, &box));
    T_FEQ(box.y, 455, 1);
    T_FEQ(box.y + box.h, 593, 1);
    tr.viewDef.minimapWorld = MAKE(rect_t, -1024, -512, 2048, 1024);
    T_ASSERT(R_MinimapCameraBounds(&frame, rays, &box));
    T_FEQ(box.y, 484, 1);
    T_FEQ(box.y + box.h, 563, 1);
    vec2_t point;
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ -384, -256 }, &point));
    T_FEQ(point.y, 541.25f, 0.1f);
    tr = saved;
}
