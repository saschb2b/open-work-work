TEST(wc3_ancestral_spirit_order, stops_when_the_two_collision_edges_reach_cast_range) {
    asoFix_t fix;
    aso_begin(&fix, 700);
    fix.walker->collision = 32;
    fix.tauren->collision = 48;
    T_ASSERT(G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    aso_run(ASO_FRAMES * 2);
    T_ASSERT(!M_IsDead(fix.tauren));
    float const walked = fix.walker->s.origin2.x;
    T_ASSERT(walked >= 270 && walked < 270 + ASO_SPEED * FRAMETIME / 1000.0f);
    aso_end(&fix);
}

TEST(wc3_ancestral_spirit_order, immediate_order_reports_the_selected_corpse_before_channel) {
    asoFix_t fix;
    aso_begin(&fix, 200);
    uint32_t const from = level.events.write;
    uint32_t const id = G_StringOrderId("ancestralspirit");
    T_ASSERT(G_IssueImmediateOrderById(fix.walker, id));
    int orders = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != fix.walker) continue;
        if (evt->type == EVENT_UNIT_SPELL_CHANNEL) T_EQ(orders, 2);
        if (evt->type != EVENT_UNIT_ISSUED_ORDER && evt->type != EVENT_UNIT_ISSUED_TARGET_ORDER) continue;
        T_EQ(evt->value, (int32_t)id);
        T_EQ(evt->type, orders ? EVENT_UNIT_ISSUED_TARGET_ORDER : EVENT_UNIT_ISSUED_ORDER);
        T_ASSERT(evt->source == (orders ? fix.tauren : NULL));
        orders++;
    }
    T_EQ(orders, 2);
    aso_run(ASO_FRAMES);
    T_FEQ(fix.walker->mana.value, ASO_MANA - 250, 1);
    aso_end(&fix);
}
