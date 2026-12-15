/* #1652: change only the source speed across hits. The victim must be strictly slower. */
TEST(wc3_bot_items_combat, speed_scroll_compares_the_attacker_on_hit) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *scroll = ic_give(hero, &ic_haste);
    edict_t *foe = ic_unit(IC_FOE, 500, IC_ENEMY);
    hero->runtime.acquisition_range = foe->runtime.acquisition_range = 0;
    T_ASSERT(ic_run(1));
    hero->unitinfo.MoveSpeed = 265;
    foe->unitinfo.MoveSpeed = 200;
    S_ResolveAttackHit(foe, hero, 10);
    T_EQ(ic_left(hero, scroll), 1);
    foe->unitinfo.MoveSpeed = 265;
    S_ResolveAttackHit(foe, hero, 10);
    T_EQ(ic_left(hero, scroll), 1);
    unit_entercombat(hero, foe);
    T_ASSERT(ic_run(11));
    T_EQ(ic_left(hero, scroll), 1);
    foe->unitinfo.MoveSpeed = 270;
    S_ResolveAttackHit(foe, hero, 10);
    T_EQ(ic_left(hero, scroll), 0);
    T_ASSERT(ic_buffed(hero, MAKEFOURCC('B','s','p','e')));
    ic_restore(f);
}
