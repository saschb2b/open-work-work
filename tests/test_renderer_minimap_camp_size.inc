/* #1096: 1.29.2 draws a creep camp as its skin model's quad, MiniMap-CreepLoc-Small.mdx (+-0.006 UI units) for weak
 * and middle camps and MiniMap-CreepLoc-Large.mdx (+-0.008) for tough ones; both were drawn 0.0155 wide. */
static float rmcs_drawn(model_t const *model, float scale) {
    renderEntity_t const camp = { .number = 1, .model = model, .scale = scale,
                                  .effect_flags = wc3_minimap_contact_set(0, WC3_MINIMAP_CONTACT_CREEP_CAMP) };
    float lo = 1e9f, hi = -1e9f;
    R_FlushMinimapMarkerBatch();
    test_marker_batch_calls = 0;
    test_marker_batch_capture = contact_on_map = true;
    R_DrawMinimapEntityMarker(&camp);
    R_FlushMinimapMarkerBatch();
    test_marker_batch_capture = contact_on_map = false;
    T_EQ(test_marker_batch_calls, 1u);
    FOR_LOOP(i, 6) lo = MIN(lo, test_marker_batch_vertices[0][i].position.x), hi = MAX(hi, test_marker_batch_vertices[0][i].position.x);
    return hi - lo;
}

TEST(renderer_game, minimap_camp_discs_take_their_models_size) {
    static texture_t disc = { .texid = 91 };
    static mdxTexture_t small_art = { .path = "ui\\Minimap\\MinimapIconCreepLoc.blp" };
    static mdxTexture_t large_art = { .path = "ui\\Minimap\\MinimapIconCreepLoc2.blp" };
    static mdxGeoset_t small_quad = { .default_bounds = { 0.00849f, { { -0.006f, -0.006f, 0.008f }, { 0.006f, 0.006f, 0.008f } } } };
    static mdxGeoset_t large_quad = { .default_bounds = { 0.01131f, { { -0.008f, -0.008f, 0.008f }, { 0.008f, 0.008f, 0.008f } } } };
    static mdxModel_t small_mdx = { .geosets = &small_quad, .textures = &small_art, .num_textures = 1 };
    static mdxModel_t large_mdx = { .geosets = &large_quad, .textures = &large_art, .num_textures = 1 };
    static model_t const small = { .modeltype = ID_MDLX, .mdx = &small_mdx };
    static model_t const large = { .modeltype = ID_MDLX, .mdx = &large_mdx };
    R_TestSetTextureLoadResult(&disc);
    T_FEQ(rmcs_drawn(&small, 1.0f), 0.012f, 0.00001f);
    T_FEQ(rmcs_drawn(&small, 1.3f), 0.0156f, 0.00001f); /* a middle camp: MinimapMiddleCampScale */
    T_FEQ(rmcs_drawn(&large, 1.0f), 0.016f, 0.00001f);
    R_TestSetTextureLoadResult(NULL);
}
