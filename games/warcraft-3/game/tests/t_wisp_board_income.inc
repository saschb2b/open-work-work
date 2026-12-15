/* Start outside boarding range. Measure the first load from actual entry,
 * then check the next payment independently of the approach (#1680). */
TEST(wc3_wisp_mining_order, walking_to_the_mine_does_not_earn_gold) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent), *wisp = wmo_wisp(762, 512);
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
    T_ASSERT(!S_CargoTransportForUnit(wisp));
    uint32_t entry = 0, first = 0;
    while (level.time < 12000) {
        level.time += FRAMETIME;
        G_RunEntities();
        if (!entry && S_CargoTransportForUnit(wisp) == mine) entry = level.time;
        int32_t const gold = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
        if (!first && gold) first = level.time;
        T_EQ(gold, !first ? 0 : level.time < first + 5000 ? 10 : 20);
        T_EQ(parent->resources, 12500 - gold);
    }
    T_ASSERT(entry && first >= entry + 4000 && first <= entry + 5000);
    T_ASSERT(first && level.time >= first + 5000);
    wmo_end(rows, old);
}
