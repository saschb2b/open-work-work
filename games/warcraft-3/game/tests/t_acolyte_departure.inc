/* Lost Temple's starting Acolyte, relative to its Haunted Mine. A timer
 * issues Harvest before the worker thinks at 1.00 s in econ-trip.j. */
static void acd_departure(bool aligned) {
    acrFixture_t fix = acr_begin_mine();
    edict_t *worker = acr_worker(183.5f, -230.25f, &acr_stock_abilities);
    if (!aligned) worker->facing = DEG2RAD(270);
    worker->unitinfo.TurnSpeed = 0.6f;
    worker->unitinfo.PropWindow = DEG2RAD(60);
    vec2_t const start = worker->s.origin2;
    level.time = 1000;
    T_ASSERT(S_AcolyteHarvestOrder(worker, fix.mine));
    G_RunEntity(worker);
    T_FEQ(Vector2_distance(&start, &worker->s.origin2), 0, 0.001f);
    acr_tick();
    if (aligned)
        T_ASSERT(Vector2_distance(&start, &worker->s.origin2) > 0);
    else
        T_FEQ(Vector2_distance(&start, &worker->s.origin2), 0, 0.001f);
    acr_tick();
    T_EQ(S_AcolyteHarvestIsActive(worker), aligned);
    acr_tick();
    T_ASSERT(S_AcolyteHarvestIsActive(worker));
    acr_end_mine(&fix);
}

TEST(wc3_acolyte_claim_range, turn_before_the_first_mining_step) {
    acd_departure(false);
    acd_departure(true);
}
