/* #1651: the carrier keeps the potion beside a quiet enemy. A distant hit can spend it immediately. */
TEST(wc3_bot_items_combat, invisibility_waits_for_damage) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.2f), *potion = ic_give(hero, &ic_invis);
    edict_t *foe = ic_unit(IC_FOE, 500, IC_ENEMY);
    hero->runtime.acquisition_range = foe->runtime.acquisition_range = 0;
    T_ASSERT(ic_run(12));
    T_EQ(hero->health.value, 200);
    T_EQ(ic_left(hero, potion), 1);
    ic_restore(f);
}

TEST(wc3_bot_items_combat, invisibility_checks_a_third_of_life_before_the_hit) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *potion = ic_give(hero, &ic_invis);
    edict_t *foe = ic_unit(IC_FOE, 1600, IC_ENEMY);
    T_ASSERT(ic_run(1));
    hero->health.max_value = 800;
    hero->health.value = 267;
    S_ResolveAttackHit(foe, hero, 10);
    T_EQ(ic_left(hero, potion), 1);
    T_ASSERT(hero->health.value < 266);
    S_ResolveAttackHit(foe, hero, 10);
    T_EQ(ic_left(hero, potion), 0);
    T_ASSERT(ic_buffed(hero, MAKEFOURCC('B','i','n','v')));
    ic_restore(f);
}
