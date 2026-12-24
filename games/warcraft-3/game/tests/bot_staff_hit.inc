/* #1653: in a seated melee game a distant hostile hit started a Staff channel on the
 * computer's Hall. A second Paladin with the same wound but no hit kept its Staff. */
TEST(wc3_bot_items_combat, distant_hit_prompts_staff_but_a_wound_alone_does_not) {
    icFix_t f = ic_install();
    edict_t *hall = ic_hall(-4000, IC_BOT);
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f);
    edict_t *foe = ic_unit(IC_FOE, 3000, IC_ENEMY);
    T_NOT_NULL(ic_give(hero, &ic_staff));
    T_ASSERT(ic_run(1));
    G_BotCreateCaptains(&game.clients[IC_BOT].ps);
    hero->health.max_value = 900;
    hero->health.value = 299;
    T_ASSERT(ic_run(12));
    T_ASSERT(!G_BotReadingPortal(hero));
    S_ResolveAttackHit(foe, hero, 5);
    T_ASSERT(ic_run(1));
    T_ASSERT(G_BotReadingPortal(hero));
    T_ASSERT(ic_run(32));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) <= 400.0f);
    ic_restore(f);
}

TEST(wc3_bot_items_combat, staff_checks_life_before_damage) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f);
    edict_t *foe = ic_unit(IC_FOE, 3000, IC_ENEMY);
    T_NOT_NULL(ic_hall(-4000, IC_BOT));
    T_NOT_NULL(ic_give(hero, &ic_staff));
    T_ASSERT(ic_run(1));
    G_BotCreateCaptains(&game.clients[IC_BOT].ps);
    hero->health.max_value = 1200;
    hero->health.value = 301;
    S_ResolveAttackHit(foe, hero, 5);
    T_ASSERT(!G_BotReadingPortal(hero));
    hero->health.value = 300;
    hero->facing = M_PI; /* toward the Hall: an item's cast turns first */
    S_ResolveAttackHit(foe, hero, 5);
    T_ASSERT(G_BotReadingPortal(hero));
    ic_restore(f);
}

/* Same hit, inventory and life. Only SetHeroesFlee changes between the two runs. */
TEST(wc3_bot_items_combat, staff_escape_requires_hero_flight) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f);
    edict_t *foe = ic_unit(IC_FOE, 3000, IC_ENEMY);
    T_NOT_NULL(ic_hall(-3000, IC_BOT));
    T_NOT_NULL(ic_give(hero, &ic_staff));
    T_ASSERT(ic_run(1));
    hero->health.max_value = 1200;
    hero->health.value = 300;
    hero->facing = M_PI; /* toward the Hall: an item's cast turns first */
    S_ResolveAttackHit(foe, hero, 25);
    T_ASSERT(!G_BotReadingPortal(hero)); /* its script has no captains */
    G_BotCreateCaptains(&game.clients[IC_BOT].ps);
    level.bots[IC_BOT].flags &= ~BOT_HEROES_FLEE;
    hero->health.value = 300;
    S_ResolveAttackHit(foe, hero, 25);
    T_ASSERT(!G_BotReadingPortal(hero));
    level.bots[IC_BOT].flags |= BOT_HEROES_FLEE;
    hero->health.value = 300;
    hero->facing = M_PI;
    S_ResolveAttackHit(foe, hero, 25);
    T_ASSERT(G_BotReadingPortal(hero));
    ic_restore(f);
}

TEST(wc3_bot_items_combat, staff_needs_a_hall_but_can_use_one_nearby) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f);
    edict_t *foe = ic_unit(IC_FOE, 3000, IC_ENEMY);
    T_NOT_NULL(ic_give(hero, &ic_staff));
    T_ASSERT(ic_run(1));
    G_BotCreateCaptains(&game.clients[IC_BOT].ps);
    hero->health.max_value = 600;
    hero->health.value = 300;
    S_ResolveAttackHit(foe, hero, 5);
    T_ASSERT(!G_BotReadingPortal(hero));
    T_NOT_NULL(ic_hall(-300, IC_BOT));
    T_ASSERT(ic_run(1));
    hero->facing = M_PI; /* toward the Hall: an item's cast turns first */
    S_ResolveAttackHit(foe, hero, 5);
    T_ASSERT(G_BotReadingPortal(hero));
    ic_restore(f);
}
