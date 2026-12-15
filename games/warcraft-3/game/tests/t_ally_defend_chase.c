#ifdef BZ_TESTS
#include "t_utils.h"
#include "ai/bot_defend.h"

/* #1783. An order to attack a Farm starts the chase before any blow lands. At gathering
 * the defenders must ignore the chaser, even if it precedes the actual hitter in the pool. */
TEST(wc3_bot_ally_defend, gathering_waits_for_a_hit_on_the_farm) {
    static umove_t chase = { "attack", NULL, NULL, CAbilityAttack };
    setup_test_world();
    level.time = 1000;
    bot_t *bot = &level.bots[2];
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_idle.ai", BOT_MELEE));
    bot->flags |= BOT_DEFEND_PLAYER;
    G_SetPlayerAlliance(bot->player, &game.clients[1].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[1].ps, bot->player, ALLIANCE_PASSIVE, true);
    edict_t *guard = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 288);
    edict_t *farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 1500, 300);
    guard->s.player = 2;
    farm->s.player = 1;
    farm->s.flags |= EF_BUILDING;
    farm->health.value = 500;
    botHoming_t walk = { .unit = guard, .spawn_time = guard->spawn_time };
    botCaptain_t home = { .home = { 256, 288 }, .home_valid = true };
    edict_t *foe = NULL;
    FOR_LOOP(i, 2) {
        foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 2000 - 400 * i, 300);
        foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
        foe->unit_state->attack1.type = ATK_NORMAL;
        foe->health.value = 420;
        foe->currentmove = &chase;
        foe->goalentity = farm;
        unit_entercombat(foe, farm);
        T_ASSERT(unit_affectingcombat(foe));
    }
    T_ASSERT(!G_BotDefendGather(bot, &walk, &home));
    S_ResolveAttackHit(foe, farm, 10);
    T_ASSERT(G_BotDefendGather(bot, &walk, &home));
    T_ASSERT(walk.foe == foe);
    G_BotStop(2);
}
#endif
