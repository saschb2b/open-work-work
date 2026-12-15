static ItemData_t scan_replenish = {
    .abilList = "AIp1", .cooldownID = "AIrg", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t scan_regen = {
    .abilList = "AIsl", .cooldownID = "AIrg", .uses = 1, .usable = true, .perishable = true,
};

/* Either whole deficit suffices. A small wound alone must not use a dual-resource potion. */
TEST(wc3_bot_nonhero_restore_scan, replenishment_checks_each_resource_separately) {
    uint32_t const priest = MAKEFOURCC('h','m','p','r');
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *life = scan_carrier(priest, SCAN_PLAYER, 0, true, 0);
    edict_t *mana = scan_carrier(priest, SCAN_PLAYER, 800, true, 25);
    edict_t *both = scan_carrier(priest, SCAN_PLAYER, -800, true, 24);
    edict_t *hero = scan_carrier(MAKEFOURCC('H','a','m','g'), SCAN_PLAYER, 1600, true, 0);
    life->health.value = 400;
    mana->health.value = 500;
    both->health.value = hero->health.value = 401;
    T_ASSERT(scan_give(life, &scan_replenish));
    T_ASSERT(scan_give(mana, &scan_replenish));
    T_ASSERT(scan_give(both, &scan_replenish));
    T_ASSERT(scan_give(hero, &scan_replenish));
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(2000 / FRAMETIME);
    T_ASSERT(!G_InventoryItem(life, 0) && life->health.value > 400);
    T_ASSERT(!G_InventoryItem(mana, 0) && mana->mana.value > 375);
    T_NOT_NULL(G_InventoryItem(both, 0));
    T_NOT_NULL(G_InventoryItem(hero, 0));
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

static void scan_opponents(void) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->players[1].playerType = kPlayerTypeHuman;
    info->players[SCAN_PLAYER].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
}

TEST(wc3_bot_nonhero_restore_scan, first_hit_checks_mana_before_the_scan) {
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    scan_opponents();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foe = scan_carrier(id, 1, -2200, true, 0);
    edict_t *ready = scan_carrier(id, SCAN_PLAYER, 0, true, 25);
    edict_t *shortfall = scan_carrier(id, SCAN_PLAYER, 200, true, 24);
    edict_t *pack = scan_carrier(id, SCAN_PLAYER, 400, false, 25);
    edict_t *hero = scan_carrier(MAKEFOURCC('H','a','m','g'), SCAN_PLAYER, 600, true, SCAN_CLARITY_MANA);
    ready->health.value = shortfall->health.value = pack->health.value = 500;
    T_ASSERT(scan_give(ready, &scan_replenish));
    T_ASSERT(scan_give(shortfall, &scan_replenish));
    T_ASSERT(scan_give(pack, &scan_replenish));
    T_ASSERT(scan_give(hero, &scan_clarity));
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(1);
    S_ResolveAttackHit(foe, ready, 10);
    S_ResolveAttackHit(foe, shortfall, 10);
    S_ResolveAttackHit(foe, pack, 10);
    S_ResolveAttackHit(foe, hero, 10);
    T_ASSERT(!G_InventoryItem(ready, 0));
    T_NOT_NULL(G_InventoryItem(shortfall, 0));
    T_NOT_NULL(G_InventoryItem(pack, 0));
    T_ASSERT(!G_InventoryItem(hero, 0));
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Three recipients on the scan, only the carrier's deficit on a hit. */
TEST(wc3_bot_nonhero_restore_scan, regeneration_scroll_distinguishes_scan_from_hit) {
    uint32_t const id = MAKEFOURCC('h','p','e','a');
    scan_opponents();
    slkTestData_t *rows = parse_slk_string(scan_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *group = scan_carrier(id, SCAN_PLAYER, 0, true, 0);
    edict_t *friend = scan_carrier(id, SCAN_PLAYER, 100, true, 0);
    scan_carrier(id, SCAN_PLAYER, 200, true, 0);
    edict_t *pair = scan_carrier(id, SCAN_PLAYER, 1200, true, 0);
    scan_carrier(id, SCAN_PLAYER, 1300, true, 0);
    edict_t *foe = scan_carrier(id, 1, -2200, true, 0);
    T_ASSERT(scan_give(group, &scan_regen));
    T_ASSERT(scan_give(pair, &scan_regen));
    T_ASSERT(G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    scan_frames(2000 / FRAMETIME);
    T_NOT_NULL(G_InventoryItem(pair, 0));
    pair->health.value = 276;
    S_ResolveAttackHit(foe, pair, 10);
    T_NOT_NULL(G_InventoryItem(pair, 0));
    T_ASSERT(pair->health.value < 275);
    S_ResolveAttackHit(foe, pair, 10);
    T_ASSERT(!G_InventoryItem(pair, 0));
    T_ASSERT(!G_InventoryItem(group, 0) && friend->health.value > 100);
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
