/* econ-trip.j translated to the fixture mine. The tree worker meets a
 * northbound miner in the eastern lane and clears it to the west. */
TEST(wc3_wisp_mining_order, crossing_harvests_leave_by_separate_lanes) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    enum { SIDE = 64 };
    static uint8_t cells[SIDE * SIDE];
    memset(cells, 0, sizeof(cells));
    for (int y = 44; y < 52; y++)
        for (int x = 44; x < 52; x++)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    for (int y = 30; y < 38; y++)
        for (int x = 32; x < 40; x++)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024,-1024}, .max = {1024,1024}));
    gi.ClearWorld();
    level.time = 1000;
    edict_t *mine = wmo_mine(&parent);
    mine->s.flags |= EF_BUILDING;
    mine->collision = 128;
    gi.LinkEntity(mine);
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 512, -576);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    edict_t *wood = wmo_wisp(328, 352), *gold = wmo_wisp(392, 297);
    edict_t *pack[] = { wood, gold, wmo_wisp(264, 297), wmo_wisp(365, 224), wmo_wisp(291, 224) };
    FOR_LOOP(i, sizeof(pack) / sizeof(*pack)) {
        pack[i]->s.model = 1;
        pack[i]->facing = DEG2RAD(270);
        pack[i]->unitinfo.TurnSpeed = 0.2f;
        pack[i]->unitinfo.PropWindow = DEG2RAD(60);
        gi.LinkEntity(pack[i]);
    }
    T_ASSERT(unit_issuetargetorder(wood, "harvest", tree));
    T_ASSERT(unit_issuetargetorder(gold, "harvest", mine));
    FOR_LOOP(i, 15) {
        G_RunEntities();
        if (i == 0) T_FEQ(wood->s.origin2.x, 328, 0.01f);
        if (i == 7) T_ASSERT(!S_CargoTransportForUnit(gold));
        if (i == 10) T_ASSERT(wood->s.origin2.x < 264);
        level.time += FRAMETIME;
    }
    T_EQ(S_CargoTransportForUnit(gold), mine);
    wmo_end(rows, old);
}

/* A worker south of the mine enters on the tick its cell reaches -160.
 * The old pre-step check charged a further full frame before boarding. */
TEST(wc3_wisp_mining_order, clear_lane_boards_on_the_arrival_step) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    level.time = 1000;
    edict_t *mine = wmo_mine(&parent), *gold = wmo_wisp(512, 342);
    gold->facing = DEG2RAD(90);
    gold->unitinfo.TurnSpeed = 0.2f;
    gold->unitinfo.PropWindow = DEG2RAD(60);
    T_ASSERT(unit_issuetargetorder(gold, "harvest", mine));
    G_RunEntities();
    T_ASSERT(!S_CargoTransportForUnit(gold));
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(gold->s.origin2.y >= 352);
    T_EQ(S_CargoTransportForUnit(gold), mine);
    wmo_end(rows, old);
}
