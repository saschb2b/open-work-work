/* Run the worker and the mine in both edict orders. The first claim starts the
 * clock even if the mine has yet to think this frame (#1817, #1680). */
static edict_t *mec_worker(void) {
    static UnitAbilities_t const ab = { .abilList = "Aaha" };
    edict_t *worker = alloc_test_unit(MAKEFOURCC('u','a','c','o'), 512, 512);
    worker->data.UnitAbilities = &ab;
    worker->s.player = game.clients[0].ps.number;
    worker->collision = 16;
    worker->unitinfo.MoveSpeed = 220;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->svflags |= SVF_MONSTER;
    unit_stand(worker);
    return worker;
}

static void mec_tick(void) {
    level.time += FRAMETIME;
    G_RunEntities();
}

/* A second arrival changes the rate but must preserve work already done. */
static void mec_run(bool first, bool pair) {
    static UnitAbilities_t const ab = { .abilList = "Abgm" };
    reset_entities();
    setup_test_world();
    level.time = 0;
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    edict_t *aco = first ? mec_worker() : NULL;
    edict_t *mine = alloc_test_unit(MAKEFOURCC('u','g','o','l'), 512, 512);
    edict_t *parent = fmi_parent();
    mine->data.UnitAbilities = &ab;
    mine->s.player = client->ps.number;
    mine->think = blight_mine_think;
    T_ASSERT(S_MineOverlayBind(mine, parent));
    if (!first) aco = mec_worker();
    while (level.time < FMI_START) mec_tick();
    T_ASSERT(S_AcolyteHarvestOrder(aco, mine));
    mec_tick();
    T_ASSERT(S_AcolyteHarvestIsActive(aco));
    vec2_t const slot = aco->s.origin2;
    uint32_t const start = level.time, period = pair ? 2500 : 5000;
    while (level.time < start + 2 * period) {
        if (pair && level.time == start + 1000)
            T_ASSERT(S_AcolyteHarvestOrder(mec_worker(), mine));
        mec_tick();
        uint32_t const paid = 10 * ((level.time - start) / period);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], paid);
        T_EQ(parent->resources, 12500 - paid);
        T_FEQ(aco->s.origin2.x, slot.x, 0.001f);
        T_FEQ(aco->s.origin2.y, slot.y, 0.001f);
    }
}

/* Repeating Harvest on the same mine must not interrupt an occupied slot. */
TEST(wc3_mine_entry_clock, repeating_harvest_keeps_the_working_slot) {
    static UnitAbilities_t const ab = { .abilList = "Abgm" };
    slkTestData_t *rows = parse_slk_string(fmi_slk), *old = G_SetSLKRows("AbilityData", rows);
    reset_entities();
    setup_test_world();
    level.time = 0;
    edict_t *aco = mec_worker(), *mine = alloc_test_unit(MAKEFOURCC('u','g','o','l'), 512, 512);
    mine->data.UnitAbilities = &ab;
    mine->s.player = aco->s.player;
    mine->think = blight_mine_think;
    edict_t *parent = fmi_parent();
    T_ASSERT(S_MineOverlayBind(mine, parent));
    T_ASSERT(G_IssueUnitTargetOrder(aco, "harvest", mine, false, aco->s.player));
    mec_tick();
    T_ASSERT(S_AcolyteHarvestIsActive(aco));
    T_ASSERT(!G_IssueUnitTargetOrder(aco, "harvest", mine, false, aco->s.player));
    T_ASSERT(S_AcolyteHarvestIsActive(aco));
    T_ASSERT(!aco->currentmove->travel);
    while (level.time < 5000) mec_tick();
    T_EQ(parent->resources, 12500u);
    mec_tick();
    T_EQ(parent->resources, 12490u);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_mine_entry_clock, first_claim_starts_income_in_either_entity_order) {
    slkTestData_t *rows = parse_slk_string(fmi_slk), *old = G_SetSLKRows("AbilityData", rows);
    mec_run(false, false);
    mec_run(true, false);
    mec_run(false, true);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
