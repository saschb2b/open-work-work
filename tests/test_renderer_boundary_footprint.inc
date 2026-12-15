/* A shifted model may cross either threshold while the interpolated unit remains on the other side. */
TEST(renderer_boundary_models, footprint_centre_does_not_move_the_tint_threshold) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 6, 6, 4, 8 };
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    uint8_t w3i[160];
    renderEntity_t unit = { .flags = RF_UNIT, .ground_snapshot_valid = true,
        .origin = { -3407, -16, 0 }, .ground_origin = { -3391, 0 } };
    tr.world = &map;
    rbt_tiles(&map, margins);
    T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
    tr.scene.fogBounds = R_FogBoundary();
    T_FEQ(R_W3BoundaryObject(&unit), 0, 0);
    unit.origin.x = 3312;
    unit.ground_origin.x = 3328;
    T_FEQ(R_W3BoundaryObject(&unit), 1, 0);
    R_W3LoadMapInfo(NULL, 0);
    tr = saved;
}
