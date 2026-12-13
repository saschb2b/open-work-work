/* Borderlands, minimap-bounds.j. The script shifts the centre to (800,400), expands and restores
 * the bounds. Projection, inverse clicks and the fog sampler all use R_MinimapWorld. */
TEST(renderer_minimap, live_world_rect_moves_fog_and_contacts_together) {
    struct render_globals saved = tr;
    war3map_t map = { .width = 97, .height = 97, .center = { -6144, -6144 } };
    uint8_t w3i[TEST_W3I_SIZE];
    int32_t const margins[4] = { 13, 13, 13, 13 };
    tr.world = &map;
    T_ASSERT(R_W3LoadMapInfo(w3i, test_w3i(w3i, 25, margins, 0)));
    tr.hasMinimap = true;
    tr.minimapRect = MAKE(rect_t, 0, 0, 116, 70.5f);
    tr.viewDef.minimapWorld = MAKE(rect_t, -2912, -1856, 7424, 4512);
    vec2_t point;
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ 800, 400 }, &point));
    T_FEQ(point.x, 58, 0.001f);
    T_FEQ(point.y, 35.25f, 0.001f);
    rect_t const uv = R_W3MinimapFogUV();
    T_FEQ(uv.x, 3232.0f / 12288, 0.0001f);
    T_FEQ(uv.y, 3488.0f / 12288, 0.0001f);
    T_FEQ(uv.w, 7424.0f / 12288, 0.0001f);
    T_FEQ(uv.h, 4512.0f / 12288, 0.0001f);
    tr.viewDef.minimapWorld = MAKE(rect_t, -6512, -6256, 13024, 12512);
    T_FEQ(R_MinimapWorld().w, 13024, 0.001f);
    tr.viewDef.minimapWorld = (rect_t){0};
    T_FEQ(R_MinimapWorld().w, 8960, 0.001f);
    T_FEQ(R_W3MinimapFogUV().x, 13.0f / 96, 0.0001f);
    tr = saved;
}
