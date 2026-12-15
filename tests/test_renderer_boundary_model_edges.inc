/* #2334's paired captures on a 64x64 probe map. Offsets are measured from the terrain border. */
TEST(renderer_boundary_models, east_and_north_tint_at_the_edge) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 6, 6, 4, 8 };
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    uint8_t w3i[160];
    renderEntity_t model = { 0 };
    tr.world = &map;
    rbt_tiles(&map, margins);
    T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
    tr.scene.fogBounds = R_FogBoundary();

    model.origin = (vec3_t){ 3327, 0, 0 };
    T_FEQ(R_W3BoundaryObject(&model), 0.0f, 0.0f);
    model.origin.x = 3328;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);
    model.origin.x = 3391;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);
    model.origin = (vec3_t){ 0, 3071, 0 };
    T_FEQ(R_W3BoundaryObject(&model), 0.0f, 0.0f);
    model.origin.y = 3072;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);
    model.origin.y = 3135;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);

    model.origin = (vec3_t){ -3391, 0, 0 };
    T_FEQ(R_W3BoundaryObject(&model), 0.0f, 0.0f);
    model.origin.x = -3392;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);
    model.origin = (vec3_t){ 0, -3647, 0 };
    T_FEQ(R_W3BoundaryObject(&model), 0.0f, 0.0f);
    model.origin.y = -3648;
    T_FEQ(R_W3BoundaryObject(&model), 1.0f, 0.0f);

    R_W3LoadMapInfo(NULL, 0);
    tr = saved;
}
