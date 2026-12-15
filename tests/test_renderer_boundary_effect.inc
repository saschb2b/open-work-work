TEST(renderer_boundary_models, an_exempt_effect_keeps_its_colour_without_disabling_fog) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 6, 6, 4, 8 };
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    uint8_t w3i[160];
    renderEntity_t effect = { .origin = { 0, -3784, 0 }, .flags = RF_NO_BOUNDARY_TINT };
    tr.world = &map;
    rbt_tiles(&map, margins);
    T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
    tr.scene.fogBounds = R_FogBoundary();
    T_FEQ(R_W3BoundaryObject(&effect), 0.0f, 0.0f);
    T_ASSERT(!(effect.flags & RF_NO_FOGOFWAR));
    effect.flags = RF_NOT_SELECTABLE;
    T_FEQ(R_W3BoundaryObject(&effect), 1.0f, 0.0f);
    R_W3LoadMapInfo(NULL, 0);
    tr = saved;
}
