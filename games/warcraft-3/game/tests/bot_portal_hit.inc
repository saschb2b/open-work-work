/* #1653: the same distant source hit a wounded Hero away from home, then the
 * Hall itself with the Hero at full life. Only the latter called the Hero home. */
TEST(wc3_bot_items, town_portal_returns_a_healthy_hero_to_the_attacked_hall) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT);
    edict_t *hall = bi_hall(-3000, BI_BOT);
    edict_t *foe = bi_unit(BI_FOE, 3000, BI_ENEMY);
    hall->targtype = TARG_STRUCTURE;
    edict_t *scroll = bi_give(hero, &bi_portal);
    T_NOT_NULL(scroll);
    T_ASSERT(bi_run(1));
    level.bots[BI_BOT].flags &= ~BOT_HEROES_FLEE;
    G_BotSetCaptainHome(&game.clients[BI_BOT].ps, 3, -3000, 0);
    hero->health.max_value = 1200;
    hero->health.value = 300;
    S_ResolveAttackHit(foe, hero, 25);
    T_ASSERT(hero->health.value < 300);
    T_ASSERT(bi_carries(hero, scroll));
    T_ASSERT(!S_UnitInvulnerable(hero));
    hero->health.value = 1200;
    S_ResolveAttackHit(foe, hall, 25);
    T_ASSERT(hall->health.value < BI_LIFE);
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(bi_run(40));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) > 2000);
    T_ASSERT(bi_run(15));
    T_ASSERT(!bi_carries(hero, scroll));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) < 400);
    bi_restore(f);
}

/* The casting Hero was the victim in the 300-distance run. Its invulnerability
 * began after damage, even though its scroll was available before the hit. */
TEST(wc3_bot_items, portal_does_not_prevent_the_hit_that_called_for_defense) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(300, BI_BOT);
    edict_t *hall = bi_hall(0, BI_BOT);
    edict_t *foe = bi_unit(BI_FOE, -4000, BI_ENEMY);
    hall->targtype = TARG_STRUCTURE;
    edict_t *scroll = bi_give(hero, &bi_portal);
    T_NOT_NULL(scroll);
    T_ASSERT(bi_run(1));
    G_BotSetCaptainHome(&game.clients[BI_BOT].ps, 3, 0, 0);
    S_ResolveAttackHit(foe, hero, 25);
    T_ASSERT(hero->health.value < BI_LIFE);
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(bi_run(55));
    T_ASSERT(!bi_carries(hero, scroll));
    bi_restore(f);
}

TEST(wc3_bot_items, town_portal_answers_a_hit_by_the_hall) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(3000, BI_BOT);
    edict_t *hall = bi_hall(0, BI_BOT);
    edict_t *foe = bi_unit(BI_FOE, -4000, BI_ENEMY);
    edict_t *guard = bi_unit(BI_FOE, 1077, BI_BOT);
    hall->targtype = TARG_STRUCTURE;
    edict_t *scroll = bi_give(hero, &bi_portal);
    T_NOT_NULL(scroll);
    T_ASSERT(bi_run(1));
    G_BotSetCaptainHome(&game.clients[BI_BOT].ps, 3, 0, 0);
    S_ResolveAttackHit(foe, guard, 1);
    T_ASSERT(bi_carries(hero, scroll));
    guard->s.origin2.x = 1076;
    gi.LinkEntity(guard);
    S_ResolveAttackHit(foe, guard, 1);
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(bi_run(55));
    T_ASSERT(!bi_carries(hero, scroll));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) < 400);
    bi_restore(f);
}
