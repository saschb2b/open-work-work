/* #1651: two close hostiles and a third whose edge is just outside, then exactly at 500. */
static void bis_edge(float radius, bool peasant) {
    slkTestData_t *rows = parse_slk_string(bis_rows);
    reset_entities();
    setup_test_world();
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.clients[BIS_BOT].ps.number = BIS_BOT;
    T_ASSERT(G_BotStart(&game.clients[BIS_BOT].ps, "test_idle.ai", BOT_MELEE));
    edict_t *hero = bis_carrier(BIS_BOT), *foe = bis_unit(BIS_ENEMY, 90);
    if (peasant) {
        static UnitBalance_t const balance = { .speed = 190 };
        hero->class_id = MAKEFOURCC('h','p','e','a');
        hero->data.UnitBalance = &balance;
    }
    T_EQ(G_UnitIsHero(hero), !peasant);
    hero->collision = peasant ? 16 : 32;
    bis_give(hero, &bis_egg, 0);
    bis_give(hero, &bis_book, 1);
    bis_unit(BIS_ENEMY, 200);
    edict_t *edge = bis_unit(BIS_ENEMY, 501 + radius);
    edge->collision = radius;
    S_ResolveAttackHit(foe, hero, 10);
    T_ASSERT(hero->health.value < 1000);
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_NOT_NULL(G_InventoryItem(hero, 1));
    edge->s.origin2.x -= 1;
    gi.LinkEntity(edge);
    unit_entercombat(hero, foe);
    bis_run(11);
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_NOT_NULL(G_InventoryItem(hero, 1));
    S_ResolveAttackHit(foe, hero, 10);
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_ASSERT(!G_InventoryItem(hero, 1));
    G_BotStop(BIS_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_bot_items_summon, hit_counts_each_enemys_collision) {
    bis_edge(16, false);
    bis_edge(31, false);
    bis_edge(32, false);
    bis_edge(16, true);
}
