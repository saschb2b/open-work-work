/* #1654: a full Salve deficit qualifies above 200 life, including on a nearby friend. */
TEST(wc3_bot_nonhero_restore_scan, salve_checks_the_recipients_deficit) {
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *self = scan_carrier(id, SCAN_PLAYER, 0, true, 0);
    edict_t *full = scan_carrier(id, SCAN_PLAYER, 1500, true, 0);
    edict_t *ally = scan_carrier(MAKEFOURCC('h','f','o','o'), SCAN_PLAYER, 1600, false, 0);
    edict_t *shortfall = scan_carrier(MAKEFOURCC('H','a','m','g'), SCAN_PLAYER, -1500, true, 0);
    self->health = MAKE(edictStat_t, .value = 630, .max_value = 1000);
    ally->health = MAKE(edictStat_t, .value = 590, .max_value = 1000); /* leave room for passive recovery */
    shortfall->health = MAKE(edictStat_t, .value = 631, .max_value = 1000);
    full->health.value = full->health.max_value;
    T_ASSERT(scan_give(self, &scan_salve));
    T_ASSERT(scan_give(full, &scan_salve));
    T_ASSERT(scan_give(shortfall, &scan_salve));
    level.framenum = 0;
    level.time = 0;
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(2000 / FRAMETIME);
    T_EQ(G_ItemCharges(G_InventoryItem(self, 0)) + G_ItemCharges(G_InventoryItem(full, 0)), 5);
    scan_frames(4000 / FRAMETIME);
    T_EQ(G_ItemCharges(G_InventoryItem(self, 0)), 2);
    T_EQ(G_ItemCharges(G_InventoryItem(full, 0)), 2);
    T_EQ(G_ItemCharges(G_InventoryItem(shortfall, 0)), 3);
    T_ASSERT(self->health.value > 630 && ally->health.value > 600);
    T_FEQ(full->health.value, 500, 0.001f);
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The order can walk into cast range from 600 plus the recipient's collision radius. */
TEST(wc3_bot_nonhero_restore_scan, salve_search_counts_the_recipients_edge) {
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = scan_carrier(id, SCAN_PLAYER, 0, true, 0);
    edict_t *ally = scan_carrier(id, SCAN_PLAYER, 617, true, 0);
    unit->health.value = 500;
    unit->unitinfo.MoveSpeed = 190;
    unit->unitinfo.TurnSpeed = 1;
    T_ASSERT(scan_give(unit, &scan_salve));
    level.framenum = 0;
    level.time = 0;
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(3000 / FRAMETIME);
    T_FEQ(unit->s.origin2.x, 0, 0.001f);
    T_EQ(G_ItemCharges(G_InventoryItem(unit, 0)), 3);
    ally->s.origin2.x = 616;
    gi.LinkEntity(ally);
    scan_frames(4000 / FRAMETIME);
    T_EQ(G_ItemCharges(G_InventoryItem(unit, 0)), 2);
    T_ASSERT(ally->health.value > 100);
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
