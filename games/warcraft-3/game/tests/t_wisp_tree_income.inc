extern float HARVEST_RANGE;

/* Time lumber from attachment, independent of how long the approach takes (#1871). */
TEST(wc3_wisp_harvest_order, lumber_starts_one_interval_after_attachment) {
    static UnitAbilities_t const ab = { .abilList = "Awha" };
    slkTestData_t *rows = parse_slk_string(who_slk), *old = G_SetSLKRows("AbilityData", rows);
    float const range = HARVEST_RANGE;
    reset_entities();
    setup_test_world();
    level.time = 0;
    HARVEST_RANGE = 128;
    edict_t *tree = who_tree(400, 0), *wisp = who_worker(MAKEFOURCC('e','w','s','p'), &ab);
    wisp->think = monster_think;
    wisp->svflags |= SVF_MONSTER;
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", tree));
    for (int i = 0; i < 40 && wisp->currentmove->travel; i++) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(level.time > FRAMETIME);
    T_ASSERT(!wisp->currentmove->travel);
    uint32_t const start = level.time;
    while (level.time < start + 16000) {
        level.time += FRAMETIME;
        G_RunEntities();
        T_FEQ(wisp->s.origin2.x, tree->s.origin2.x, 0.001f);
        T_FEQ(wisp->s.origin2.y, tree->s.origin2.y, 0.001f);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 5 * ((level.time - start) / 8000));
    }
    /* Unlike an Acolyte, the attached Wisp takes a repeat and restarts the interval. */
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", tree));
    FOR_LOOP(i, 80) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 10);
    level.time += FRAMETIME;
    G_RunEntities();
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 15);
    HARVEST_RANGE = range;
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
