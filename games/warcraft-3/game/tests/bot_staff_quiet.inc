#include "ai/bot_salve.h"

/* #1653: four seconds beside a paused Footman, far from an owned hall, never started a channel. */
TEST(wc3_bot_items_combat, quiet_enemy_does_not_prompt_staff) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.18f), *foe = ic_unit(IC_FOE, 130, IC_ENEMY);
    T_NOT_NULL(ic_hall(-3000, IC_BOT));
    T_NOT_NULL(ic_give(hero, &ic_staff));
    hero->runtime.acquisition_range = foe->runtime.acquisition_range = 0;
    T_ASSERT(ic_run(0));
    level.bots[IC_BOT].flags &= ~BOT_HEROES_FLEE;
    FOR_LOOP(i, 40) {
        T_ASSERT(ic_run(1));
        T_ASSERT(!G_BotReadingPortal(hero));
    }
    T_EQ(hero->health.value, 180);
    T_EQ(hero->s.origin2.x, 0);
    ic_restore(f);
}
