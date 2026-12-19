#ifdef BZ_TESTS
#include "t_utils.h"

void priority_checkpoint(bool restart, bool active);

TEST(wc3_bot_save, loaded_computer_drinks_only_with_saved_ai) {
    priority_checkpoint(false, false);
    priority_checkpoint(false, true);
}

TEST(wc3_bot_save, resume_sleep_without_replaying_main) {
    cstring_t file = Test_TempPath("bot-resume.bin");
    reset_entities();
    setup_test_world();
    player_t *owner = &game.clients[1].ps;
    level.time = 300;
    T_ASSERT(G_BotStart(owner, "test_resume.ai", BOT_MELEE));
    G_BotRunFrame();
    T_STREQ(owner->name, "entered");
    uint32_t triggers = level.num_triggers;
    T_ASSERT(triggers > 0);
    G_BotSetCaptainHome(owner, 3, 384, 512);
    T_ASSERT(G_BotStart(&game.clients[3].ps, "test_idle.ai", BOT_CAMPAIGN));
    G_BotRunFrame();
    G_BotPause(3, true);
    T_ASSERT(G_BotPushCommand(owner, 17, 91));
    strlcpy(game.clients[1].jass.name, "checkpoint", sizeof(game.clients[1].jass.name));
    level.time = 1300;
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_idle.ai", BOT_CAMPAIGN));
    T_ASSERT(ReadGame(file));
    remove(file);
    T_NOT_NULL(level.bots[1].vm);
    T_NULL(level.bots[2].vm);
    T_NOT_NULL(level.bots[3].vm);
    T_EQ(level.bots[3].mode, BOT_CAMPAIGN);
    T_ASSERT(level.bots[3].paused);
    T_EQ(level.num_triggers, triggers);
    T_EQ(level.bots[1].captains[BOT_CAPTAIN_ATTACK].home.x, 384);
    T_EQ(level.bots[1].mode, BOT_MELEE);
    T_ASSERT(level.bots[1].flags & BOT_HEROES_FLEE);
    T_EQ(G_BotLastCommand(owner), 17);
    T_EQ(G_BotLastData(owner), 91);
    level.time = 2299;
    G_BotRunFrame();
    T_STREQ(owner->name, "checkpoint");
    level.time = 2300;
    G_BotRunFrame();
    T_STREQ(owner->name, "resumed");
    G_BotShutdown();
}

/* A refill after loading still ranks the survivors by the trips measured before (#2725). */
TEST(wc3_bot_save, a_towns_wood_list_keeps_its_trips) {
    cstring_t file = Test_TempPath("bot-wood-list.bin");
    reset_entities();
    setup_test_world();
    edict_t *tree = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 256, 0);
    uint32_t const index = (uint32_t)(tree - g_edicts);
    botTown_t town = { .origin = { 64, 128 }, .nexttree = 1 };
    town.trees[0] = MAKE(botTree_t, tree, tree->spawn_time, 1234);
    town.trees[1] = MAKE(botTree_t, NULL, 7, 5678);
    T_ASSERT(G_BotStart(&game.clients[1].ps, "test_idle.ai", BOT_MELEE));
    level.bots[1].towns = gi.MemAlloc(sizeof(town));
    *level.bots[1].towns = town;
    ARRAY_COUNT(level.bots[1].towns) = 1;
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(ARRAY_COUNT(level.bots[1].towns), 1u);
    botTown_t const *loaded = level.bots[1].towns;
    T_EQ(loaded->nexttree, 1u);
    T_EQ(loaded->trees[0].tree, g_edicts + index);
    T_EQ(loaded->trees[0].spawn_time, g_edicts[index].spawn_time);
    T_EQ(loaded->trees[0].trip, 1234);
    T_EQ(loaded->trees[1].trip, 5678);
    G_BotShutdown();
}
#endif
