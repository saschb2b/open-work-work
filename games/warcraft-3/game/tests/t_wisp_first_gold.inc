/* wisp-first-gold.j staggers entry across the idle mine's tick. Each first
 * payment follows entry by a full rotation, even when the mine thinks first. */
static void wfg_entry(uint32_t start, bool mine_first) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent), *wisp = wmo_wisp(672, 512);
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    for (level.time = 0; level.time <= start + 10000; level.time += FRAMETIME) {
        if (mine_first) G_RunEntity(mine);
        if (level.time == start) {
            T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
            T_EQ(S_CargoTransportForUnit(wisp), mine);
        }
        if (!mine_first) G_RunEntity(mine);
        int32_t const gold = level.time < start ? 0 : 10 * ((level.time - start) / 5000);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold);
        T_EQ(mine->resources, 12500 - gold);
    }
    wmo_end(rows, old);
}

TEST(wc3_wisp_mining_order, first_entry_starts_the_rotation) {
    wfg_entry(1100, false);
    wfg_entry(1700, true);
    wfg_entry(2000, false);
    wfg_entry(2000, true);
}

TEST(wc3_wisp_mining_order, full_mine_pays_each_interval) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    G_RunEntity(mine);
    level.time = 1300;
    FOR_LOOP(i, 5) T_ASSERT(S_CargoTryLoad(mine, wmo_wisp(672, 512)));
    for (; level.time <= 11300; level.time += FRAMETIME) {
        G_RunEntity(mine);
        int32_t const gold = 10 * ((level.time - 1300) / 1000);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold);
        T_EQ(mine->resources, 12500 - gold);
    }
    wmo_end(rows, old);
}

/* A script takes the gold (mine-wisp-empty.j). With a Wisp at work the mine dies when that one's next load is due. One
 * that was empty before takes the Wisp in and stands, and pays nothing when it has gold again. Both died at once. */
TEST(wc3_wisp_mining_order, an_emptied_mine_dies_with_the_next_load_only) {
    FOR_LOOP(empty, 2) {
        slkTestData_t *rows, *old;
        edict_t *parent;
        wmo_begin(&rows, &old);
        edict_t *mine = wmo_mine(&parent);
        gameClient_t *client = &game.clients[0];
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
        if (empty) mine->resources = 0;
        T_ASSERT(S_CargoTryLoad(mine, wmo_wisp(672, 512)));
        for (; level.time < 30000; level.time += FRAMETIME) {
            if (!empty && level.time == 6000) mine->resources = 0;
            if (empty && level.time == 20000) mine->resources = 100;
            G_RunEntity(mine);
            T_EQ(M_IsDead(mine), !empty && level.time >= 10000);
        }
        T_EQ(M_IsDead(parent), !empty);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], empty ? 0 : 10);
        wmo_end(rows, old);
    }
}

/* The next Wisp fills slot one before it comes due. It must not move slot
 * zero's deadline or reset the rotation on an already occupied mine. */
TEST(wc3_wisp_mining_order, second_entry_keeps_the_rotation) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    for (level.time = 0; level.time <= 7100; level.time += FRAMETIME) {
        if (level.time == 1100 || level.time == 1600)
            T_ASSERT(S_CargoTryLoad(mine, wmo_wisp(672, 512)));
        G_RunEntity(mine);
        int32_t const gold = level.time < 2100 ? 0 : level.time < 6100 ? 10 : level.time < 7100 ? 20 : 30;
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold);
        T_EQ(mine->resources, 12500 - gold);
    }
    wmo_end(rows, old);
}
