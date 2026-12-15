TEST(wc3_morph_back, neutral_hostile_bear_form_does_not_repeat_creation_orders) {
    char const *const texts[5] = { mbk_abilities, mbk_unit_ui, mbk_unit_data, mbk_unit_balance, mbk_unit_abilities };
    mbkFix_t fix;
    reset_entities();
    setup_test_world();
    level.time = MBK_START;
    FOR_LOOP(i, 5) {
        fix.rows[i] = parse_slk_string(texts[i]);
        fix.old[i] = G_SetSLKRows(mbk_tables[i], fix.rows[i]);
    }
    T_ASSERT(G_TestPushAbilityConfig(mbk_profile));
    edict_t *unit = alloc_test_unit(FS_SLKKey("edoc"), 0, 0);
    unit->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    SP_SpawnUnit(unit);
    T_ASSERT(unit->orders->creep_guard_enabled);
    T_EQ(G_GetIssuedOrderId(unit), 851974u);
    unit->mana.value = unit->mana.max_value = 200;
    uint32_t const from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(unit, "bearform"));
    mbk_run(20);
    T_EQ(unit->class_id, FS_SLKKey("edcm"));
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("bearform"));
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict == unit && event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER)
            T_EQ((uint32_t)event->value, G_OrderId("bearform"));
    }
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 5) {
        G_SetSLKRows(mbk_tables[i], fix.old[i]);
        free_slk_rows(fix.rows[i]);
    }
}
