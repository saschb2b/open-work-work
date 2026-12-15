/* A tree inside the forest has a clear approach to attachment range, but
 * the centre itself is blocked. Steering to a field seed can miss the lane. */
TEST(wc3_wisp_harvest_order, open_lane_ends_at_attachment_range) {
    enum { SIDE = 64 };
    static uint8_t cells[SIDE * SIDE];
    static UnitAbilities_t const ab = { .abilList = "Awha" };
    slkTestData_t *rows = parse_slk_string(who_slk), *old = G_SetSLKRows("AbilityData", rows);
    float const range = HARVEST_RANGE;
    reset_entities();
    setup_test_world();
    level.time = 0;
    HARVEST_RANGE = 128;
    memset(cells, 0, sizeof(cells));
    for (int y = 28; y < 35; y++)
        for (int x = 30; x < 42; x++)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024,-1024}, .max = {1024,1024}));
    edict_t *tree = who_tree(0, 0), *wisp = who_worker(MAKEFOURCC('e','w','s','p'), &ab);
    wisp->s.origin2 = MAKE(vec2_t, 0, 672);
    wisp->think = monster_think;
    wisp->svflags |= SVF_MONSTER;
    wisp->facing = DEG2RAD(270);
    gi.LinkEntity(wisp);
    CM_BakeStaticObstacles();
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", tree));
    FOR_LOOP(i, 30) {
        level.time += FRAMETIME;
        G_RunEntities();
        T_ASSERT(fabsf(wisp->s.origin2.x) < 32);
    }
    T_ASSERT(!wisp->currentmove->travel);
    T_EQ(wisp->goalentity, tree);
    HARVEST_RANGE = range;
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Rounding the projected point at this bearing puts it outside 128.
 * The following think must attach instead of trying the same step again. */
TEST(wc3_wisp_harvest_order, oblique_last_step_reaches_attachment_range) {
    static UnitAbilities_t const ab = { .abilList = "Awha" };
    slkTestData_t *rows = parse_slk_string(who_slk), *old = G_SetSLKRows("AbilityData", rows);
    float const range = HARVEST_RANGE;
    reset_entities();
    setup_test_world();
    level.time = 0;
    HARVEST_RANGE = 128;
    edict_t *tree = who_tree(512, 512), *wisp = who_worker(MAKEFOURCC('e','w','s','p'), &ab);
    wisp->s.origin2 = MAKE(vec2_t, 515, 652);
    wisp->think = monster_think;
    wisp->svflags |= SVF_MONSTER;
    gi.LinkEntity(wisp);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", tree));
    FOR_LOOP(i, 2) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(!wisp->currentmove->travel);
    T_FEQ(wisp->s.origin2.x, tree->s.origin2.x, 0.001f);
    T_FEQ(wisp->s.origin2.y, tree->s.origin2.y, 0.001f);
    HARVEST_RANGE = range;
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
