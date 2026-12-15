/* #1654: separated Peasants each carry their own Salve. Check the charge, recipient and next decision. */
TEST(wc3_bot_nonhero_restore_scan, salve_treats_one_wounded_carrier_per_pass) {
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *high = scan_carrier(id, SCAN_PLAYER, -2800, true, 0);
    edict_t *light = scan_carrier(id, SCAN_PLAYER, -1400, true, 0);
    edict_t *first = scan_carrier(id, SCAN_PLAYER, 0, true, 0);
    edict_t *next = scan_carrier(id, SCAN_PLAYER, 1400, true, 0);
    high->health = MAKE(edictStat_t, .value = 201, .max_value = 370);
    light->health = MAKE(edictStat_t, .value = 171, .max_value = 220);
    first->health = MAKE(edictStat_t, .value = 170, .max_value = 220);
    next->health = MAKE(edictStat_t, .value = 200, .max_value = 370);
    T_ASSERT(scan_give(high, &scan_salve));
    T_ASSERT(scan_give(light, &scan_salve));
    T_ASSERT(scan_give(first, &scan_salve));
    T_ASSERT(scan_give(next, &scan_salve));
    level.framenum = 0;
    level.time = 0;
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(2000 / FRAMETIME - 1);
    T_EQ(G_ItemCharges(G_InventoryItem(first, 0)), 3);
    scan_frames(1);
    T_EQ(G_ItemCharges(G_InventoryItem(first, 0)), 2);
    T_EQ(G_ItemCharges(G_InventoryItem(next, 0)), 3);
    scan_frames(2000 / FRAMETIME);
    T_ASSERT(first->health.value > 170);
    T_EQ(G_ItemCharges(G_InventoryItem(high, 0)), 3);
    T_EQ(G_ItemCharges(G_InventoryItem(next, 0)), 2);
    T_EQ(G_ItemCharges(G_InventoryItem(light, 0)), 3);
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
