/* #1653: a healthy Paladin also answered a hit on its player's Footman south of the Hall. */
TEST(wc3_bot_items_combat, healthy_staff_carrier_returns_to_defend_a_guard) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(3000, IC_BOT, 1.0f);
    edict_t *hall = ic_hall(0, IC_BOT);
    edict_t *guard = ic_unit(IC_FOE, -1077, IC_BOT);
    edict_t *foe = ic_unit(IC_FOE, -4000, IC_ENEMY);
    T_NOT_NULL(ic_give(hero, &ic_staff));
    T_ASSERT(ic_run(1));
    level.bots[IC_BOT].flags &= ~BOT_HEROES_FLEE;
    G_BotSetCaptainHome(&game.clients[IC_BOT].ps, 3, 0, 0);
    S_ResolveAttackHit(foe, guard, 1);
    T_ASSERT(!G_BotReadingPortal(hero));
    guard->s.origin2.x = -1076;
    gi.LinkEntity(guard);
    hero->facing = M_PI; /* toward the Hall: an item's cast turns first */
    S_ResolveAttackHit(foe, guard, 1);
    T_ASSERT(G_BotReadingPortal(hero));
    T_ASSERT(ic_run(32));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) < 400);
    ic_restore(f);
}
