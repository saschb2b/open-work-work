/* #2653. W3E marks tiles at their southwest vertices. The extra row and column stay clear. */
TEST(renderer_boundary_models, terrain_edges_move_independently_of_minimap_margins) {
    struct render_globals saved = tr;
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    uint8_t w3i[160];
    int32_t const margins[4] = { 7, 5, 5, 7 };
    tr.world = &map;
    tr.viewDef.minimapWorld = (rect_t){ 0 };
    for (int i = 0; i <= 1; i++) {
        rbt_tiles(&map, (int32_t[]){ 6 + i, 6 - i, 4 + i, 8 - i });
        T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
        T_FEQ(R_MinimapWorld().x, -3200, 0);
        T_FEQ(R_MinimapWorld().y, -3456, 0);
        vec4_t const edge = R_FogBoundary();
        tr.scene.fogBounds = edge;
        T_FEQ(edge.x, (6 + i) / 64.0f, 0);
        T_FEQ(edge.y, (4 + i) / 64.0f, 0);
        T_FEQ(edge.z, (58 + i) / 64.0f, 0);
        T_FEQ(edge.w, (56 + i) / 64.0f, 0);
        renderEntity_t tree = { .origin = { -3392 + 128 * i, -3648 + 128 * i, 0 } };
        T_FEQ(R_W3BoundaryObject(&tree), 1, 0);
        tree.origin.x++;
        tree.origin.y++;
        T_FEQ(R_W3BoundaryObject(&tree), 0, 0);
        tree.origin = (vec3_t){ 3328 + 128 * i, 3072 + 128 * i, 0 };
        T_FEQ(R_W3BoundaryObject(&tree), 1, 0);
        tree.flags = RF_NO_BOUNDARY_TINT;
        T_FEQ(R_W3BoundaryObject(&tree), 0, 0);
    }
    rbt_tiles(&map, (int32_t[]){ 6, 6, 4, 8 });
    war3mapVertex_t *vertices = map.vertices;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++)
            vertices[y * 65 + x].boundary = x < 7 || x >= 59 || y < 5 || y >= 57;
    T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
    T_FEQ(R_FogBoundary().x, 7.0f / 64, 0);
    T_FEQ(R_FogBoundary().z, 58.0f / 64, 0);
    rbt_tiles(&map, (int32_t[]){ 0, 0, 0, 0 });
    R_W3InvalidateBoundary();
    T_FEQ(R_FogBoundary().x, 0, 0);
    T_FEQ(R_FogBoundary().w, 1, 0);
    R_W3LoadMapInfo(NULL, 0);
    tr = saved;
}
