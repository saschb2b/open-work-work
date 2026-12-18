/* #2797: world cursor picking over elevated walkable bridges, bridge-conformed AoE decals,
 * and excluding walkable ground surfaces from green AoE target tinting. */
extern line3_t test_renderer_screen_ray;
extern bool test_renderer_screen_ray_active;

TEST(renderer_game, trace_location_prefers_closest_walkable_surface_over_terrain_behind_it) {
    war3mapVertex_t verts[4] = {
        { .accurate_height = 0x2000, .level = 2 }, { .accurate_height = 0x2000, .level = 2 },
        { .accurate_height = 0x2000, .level = 2 }, { .accurate_height = 0x2000, .level = 2 },
    };
    war3map_t map = { .width = 2, .height = 2, .center = { -64.0f, -64.0f }, .vertices = verts };
    model_t bridge_model = { 0 };
    renderEntity_t entities[] = {
        { .origin = { 0.0f, -140.0f, 280.0f }, .model = &bridge_model, .flags = RF_GROUND_SURFACE },
        { .origin = { 0.0f, -100.0f, 350.0f }, .model = &bridge_model, .flags = RF_GROUND_SURFACE | RF_HIDDEN },
        { .origin = { 0.0f, -120.0f, 320.0f }, .model = &bridge_model, .flags = 0 },
    };
    viewDef_t view = { .entities = entities, .num_entities = 3 };
    war3map_t const *saved_world = tr.world;
    vec3_t point = { 0 };

    /* Angled camera ray passes through bridge deck at (0, -140, 280) and terrain at (0, 50, 0). */
    tr.world = &map;
    test_renderer_screen_ray = (line3_t){ .a = { 0.0f, -900.0f, 1400.0f }, .b = { 0.0f, 240.0f, -280.0f } };
    test_renderer_screen_ray_active = true;
    test_walkable_hit_3d = true;
    test_walkable_hit_from_origin = true;
    test_walkable_accept_hits = true;

    T_ASSERT(R_TraceLocation(&view, 512.0f, 290.0f, &point));
    T_FEQ(point.x, 0.0f, 0.01f);
    T_FEQ(point.y, -140.0f, 0.01f);
    T_FEQ(point.z, 280.0f, 0.01f);

    /* When the bridge is hidden, the ray falls through to the terrain below. */
    entities[0].flags |= RF_HIDDEN;
    T_ASSERT(R_TraceLocation(&view, 512.0f, 290.0f, &point));
    T_FEQ(point.z, 0.0f, 0.5f);
    T_ASSERT(point.y > 0.0f);

    /* When a surface is behind the terrain along the ray, terrain still wins. */
    entities[0].flags &= ~RF_HIDDEN;
    entities[0].origin = (vec3_t){ 0.0f, 180.0f, -190.0f };
    T_ASSERT(R_TraceLocation(&view, 512.0f, 290.0f, &point));
    T_FEQ(point.z, 0.0f, 0.5f);

    test_walkable_hit_3d = false;
    test_walkable_hit_from_origin = false;
    test_renderer_screen_ray_active = false;
    tr.world = saved_world;
}

TEST(renderer_game, bridge_supported_decal_defers_and_conforms_above_bridge_deck) {
    struct render_globals saved = tr;
    model_t bridge_model = { 0 };
    texture_t decal_tex = { .texid = 77 };
    renderEntity_t entities[] = {
        { .origin = { 0.0f, -140.0f, 0.0f }, .model = &bridge_model, .flags = RF_GROUND_SURFACE,
          .number = 10, .radius = 128.0f, .scale = 1.0f },
        { .origin = { 0.0f, -140.0f, 280.0f }, .model = &bridge_model, .flags = RF_UNIT,
          .number = 11, .radius = 32.0f, .scale = 1.0f },
    };
    renderDecal_t decals[] = {
        { .origin = { 0.0f, -140.0f }, .texture = &decal_tex, .color = COLOR32_WHITE, .radius = 160.0f },
    };
    viewDef_t view = {
        .entities = entities, .num_entities = 2,
        .decals = decals, .num_decals = 1,
        .cursor_area_origin = { 0.0f, -140.0f }, .cursor_area_radius = 160.0f,
        .rdflags = RDF_NOFRUSTUMCULL,
    };

    test_walkable_hit_3d = false;
    test_walkable_hit_from_origin = false;
    test_walkable_accept_hits = true;
    test_walkable_hit_z = 260.0f;
    R_ConformGroundSurfaces(&view);
    T_ASSERT(decals[0].supported);

    tr.viewDef = view;
    /* Area preview tints the unit standing on the bridge, never the walkable bridge surface itself. */
    T_ASSERT(!R_W3InCursorArea(&entities[0]));
    T_ASSERT(R_W3InCursorArea(&entities[1]));

    /* Pre-entity terrain decal pass skips supported decals; post-entity supported overlay pass draws them conformed. */
    test_splat_batch_adds = 0;
    test_splat_verts_draws = 0;
    test_splat_verts_count = 0;
    R_DrawDecals();
    T_EQ(test_splat_batch_adds, 0u);
    R_DrawSupportedEntityOverlays();
    T_EQ(test_splat_verts_draws, 1u);
    T_EQ(test_splat_verts_count, (uint32_t)(W3_DECAL_GRID_STEPS * W3_DECAL_GRID_STEPS * 6));
    T_FEQ(test_splat_verts_min_z, 260.0f + W3_DECAL_SURFACE_LIFT, 0.01f);
    T_FEQ(test_splat_verts_max_z, 260.0f + W3_DECAL_SURFACE_LIFT, 0.01f);

    /* Without walkable surfaces, R_ConformGroundSurfaces clears stale supported bits. */
    view.num_entities = 0;
    R_ConformGroundSurfaces(&view);
    T_ASSERT(!decals[0].supported);
    tr = saved;
}
