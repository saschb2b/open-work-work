/* #1654: the Peasant retained Town Portal through the quiet pass and hits. A manual order still works. */
TEST(wc3_bot_items, peasant_keeps_a_usable_town_portal) {
    biFix_t f = bi_install();
    edict_t *hall = bi_hall(-800, BI_BOT), *unit = bi_hero(600, BI_BOT);
    hall->targtype = TARG_STRUCTURE;
    unit->class_id = MAKEFOURCC('h','p','e','a');
    static UnitBalance_t const worker = { .speed = 190 };
    unit->data.UnitBalance = &worker;
    T_ASSERT(!G_UnitIsHero(unit));
    edict_t *scroll = bi_give(unit, &bi_portal);
    T_NOT_NULL(scroll);
    unit->health.value = 150;
    T_ASSERT(bi_run(40));
    T_ASSERT(bi_carries(unit, scroll));
    edict_t *foe = bi_unit(BI_FOE, 730, BI_ENEMY);
    S_ResolveAttackHit(foe, unit, 10);
    T_ASSERT(unit->health.value < 150);
    T_ASSERT(bi_run(20));
    T_ASSERT(bi_carries(unit, scroll));
    spellTarget_t const target = { .type = SPELL_TARGET_UNIT, .entity = hall };
    T_ASSERT(G_OrderUseItem(unit, scroll, &target));
    T_ASSERT(bi_run(60));
    T_ASSERT(!bi_carries(unit, scroll));
    T_ASSERT(Vector2_distance(&unit->s.origin2, &hall->s.origin2) < 400);
    bi_restore(f);
}
