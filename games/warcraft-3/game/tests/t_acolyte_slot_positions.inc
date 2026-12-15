/* Lost Temple stock Abgm, measured relative to GetUnitX/Y of the mine (#2495). */
TEST(wc3_acolyte_claim_range, settled_slots_follow_the_mining_ring) {
    acrFixture_t fix = acr_begin_mine();
    edict_t *east = acr_worker(264, 0, &acr_stock_abilities);
    edict_t *south = acr_worker(158.4f, -211.2f, &acr_stock_abilities);
    T_ASSERT(S_AcolyteHarvestOrder(east, fix.mine));
    T_ASSERT(S_AcolyteHarvestOrder(south, fix.mine));
    acr_tick();
    acr_tick();
    T_ASSERT(S_AcolyteHarvestIsActive(east));
    T_ASSERT(S_AcolyteHarvestIsActive(south));
    T_FEQ(east->s.origin2.x - fix.mine->s.origin2.x, 206.211f, 0.002f);
    T_FEQ(east->s.origin2.y - fix.mine->s.origin2.y, 77.803f, 0.002f);
    T_FEQ(south->s.origin2.x - fix.mine->s.origin2.x, 133.557f, 0.002f);
    T_FEQ(south->s.origin2.y - fix.mine->s.origin2.y, -145.805f, 0.002f);
    acr_end_mine(&fix);
}
