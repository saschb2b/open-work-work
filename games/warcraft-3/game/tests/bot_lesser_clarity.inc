/* #1654: Lesser Clarity has its own mana amount even though the two potions share a cooldown. */
TEST(wc3_bot_nonhero_restore_scan, lesser_clarity_uses_its_own_amount) {
    static ItemData_t lesser = { .abilList = "AIpl", .cooldownID = "AIpr", .uses = 1, .usable = true,
                                 .perishable = true };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    edict_t *ready = scan_carrier(id, SCAN_PLAYER, 0, true, 110);
    edict_t *shortfall = scan_carrier(id, SCAN_PLAYER, 1200, true, 109);
    T_ASSERT(scan_give(ready, &lesser));
    T_ASSERT(scan_give(shortfall, &lesser));
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(2000 / FRAMETIME);
    T_ASSERT(!G_InventoryItem(ready, 0));
    T_ASSERT(ready->mana.value > 290);
    T_NOT_NULL(G_InventoryItem(shortfall, 0));
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
