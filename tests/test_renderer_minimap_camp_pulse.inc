/* #1096: 1.29.2's camp discs pulse. MiniMap-CreepLoc-Small.mdx and -Large.mdx blend their one layer with a KMTA of
 * 1, 0.5, 1 over the Stand sequence (4000..6000 ms), and retail frames showed every camp dim and brighten together. We
 * drew the disc at full alpha. The key track itself is MDLX_EvaluateLayerAlpha's (test-mdx-geoset's
 * test_mdx_layer_alpha.inc); this harness does not link r_mdx_geoset.c, so its stand-in records the frame asked for
 * and answers the track's 1, 0.5, 1 as a straight line. */
static uint32_t rmcp_frame;

float MDLX_EvaluateLayerAlpha(mdxModel_t const *model, mdxMaterial_t const *material,
                              mdxMaterialLayer_t const *layer, uint32_t frame) {
    (void)model, (void)material, (void)layer;
    rmcp_frame = frame;
    return frame <= 5000 ? 1.0f - (frame - 4000) / 2000.0f : 0.5f + (frame - 5000) / 2000.0f;
}

static uint8_t rmcp_alpha_at(model_t const *model, uint32_t time) {
    renderEntity_t const camp = { .number = 1, .model = model, .scale = 1.0f,
                                  .effect_flags = wc3_minimap_contact_set(0, WC3_MINIMAP_CONTACT_CREEP_CAMP) };
    tr.viewDef.time = time;
    R_FlushMinimapMarkerBatch();
    test_marker_batch_calls = 0;
    test_marker_batch_capture = contact_on_map = true;
    R_DrawMinimapEntityMarker(&camp);
    R_FlushMinimapMarkerBatch();
    test_marker_batch_capture = contact_on_map = false;
    T_EQ(test_marker_batch_calls, 1u);
    return test_marker_batch_vertices[0][0].color.a;
}

TEST(renderer_game, minimap_camp_discs_pulse_with_their_models_alpha) {
    struct render_globals saved = tr;
    static texture_t disc = { .texid = 91 };
    static mdxTexture_t art = { .path = "ui\\Minimap\\MinimapIconCreepLoc.blp" };
    static mdxGeoset_t quad = { .default_bounds = { 0.00849f, { { -0.006f, -0.006f, 0.008f }, { 0.006f, 0.006f, 0.008f } } } };
    static mdxMaterialLayer_t layer = { .blendMode = BLEND_MODE_BLEND, .staticAlpha = 1.0f };
    static mdxMaterial_t material = { .num_layers = 1, .layers = &layer };
    static mdxSequence_t stand = { .interval = { 4000, 6000 } };
    static mdxModel_t mdx = { .geosets = &quad, .textures = &art, .num_textures = 1, .materials = &material,
                              .sequences = &stand, .num_sequences = 1 };
    static model_t const camp = { .modeltype = ID_MDLX, .mdx = &mdx };
    R_TestSetTextureLoadResult(&disc);
    T_EQ(rmcp_alpha_at(&camp, 0), 255);
    T_EQ(rmcp_frame, 4000u);
    T_FEQ(rmcp_alpha_at(&camp, 500), 191, 1);
    T_FEQ(rmcp_alpha_at(&camp, 1000), 128, 1);
    T_EQ(rmcp_frame, 5000u);
    T_FEQ(rmcp_alpha_at(&camp, 3000), 128, 1); /* the loop: 3000 ms is 1000 ms into the second one */
    T_EQ(rmcp_frame, 5000u);
    tr.viewDef.hud_ahead = 500; /* a paused scene: the camps pulse on (#2108) */
    T_FEQ(rmcp_alpha_at(&camp, 3000), 191, 1);
    T_EQ(rmcp_frame, 5500u);
    R_TestSetTextureLoadResult(NULL);
    tr = saved;
}
