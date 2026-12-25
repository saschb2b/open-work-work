#ifdef BZ_TESTS
#include "t_captain_fixture.h"

void priority_checkpoint(bool restart, bool active);

TEST(wc3_bot_save, loaded_computer_drinks_with_and_without_its_ai) {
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

/* Where a computer is at home and which mine it goes for next. Chosen anew after a load, the mine could be another one while
 * its script still counts on the first (#3392). */
TEST(wc3_bot_save, a_computers_next_mine_and_home_stand_after_a_load) {
    cstring_t file = Test_TempPath("bot-expansion.bin");
    bot_t *bot = &level.bots[1];
    reset_entities();
    setup_test_world();
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 256, 0);
    uint32_t const index = (uint32_t)(mine - g_edicts), serial = mine->serial;
    T_ASSERT(G_BotStart(&game.clients[1].ps, "test_idle.ai", BOT_MELEE));
    bot->home = MAKE(botHome_t, .at = { -384, 640 }, .valid = true);
    bot->expansion = MAKE(botExpansion_t, .mine = { mine, serial }, .site = 4, .until = 9000);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(!bot->home.valid && !bot->expansion.until);
    T_ASSERT(ReadGame(file));
    remove(file);
    T_ASSERT(bot->home.valid);
    T_FEQ(bot->home.at.x, -384, 0.001f);
    T_FEQ(bot->home.at.y, 640, 0.001f);
    T_EQ(bot->expansion.mine.unit, g_edicts + index);
    T_EQ(bot->expansion.mine.serial, serial);
    T_EQ(bot->expansion.site, 4);
    T_EQ(bot->expansion.until, 9000u);
    G_BotShutdown();
}

/* An attack captain is no unit: only its own record says where it is, how fast it goes, what for, and that it waits for a
 * member who joined it a moment ago (#2139, #3389). */
TEST(wc3_bot_save, a_captain_on_its_way_goes_on_after_a_load) {
    cstring_t file = Test_TempPath("bot-captain.bin");
    player_t *player = capt_camp(2);
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *foe = capt_unit(1200, 0, CAPT_FOE), *late = capt_unit(CAPT_BASE, 64, CAPT_BOT);
    late->unitinfo.MoveSpeed = 200.0f;
    G_BotAttackMoveKill(player, foe);
    capt_run(2000);
    G_BotInitAssault(player);
    T_ASSERT(!G_BotAddAssault(player, 4, CAPT_FOOT));
    captain->fresh = true; /* by hand: this captain has been out */
    botCaptain_t const saved = *captain;
    T_ASSERT(saved.at.x > CAPT_BASE + 400);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_EQ(captain->state, BOT_CAPTAIN_IDLE);
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(ARRAY_COUNT(captain->units), 3u);
    T_EQ(captain->claimed, 3u);
    T_EQ(captain->desired, 4u);
    T_EQ(captain->state, BOT_CAPTAIN_ACTIVE);
    T_EQ(captain->target, foe);
    T_EQ(captain->born, foe->spawn_time);
    T_EQ(ARRAY_COUNT(captain->strays), 1u);
    T_ASSERT(captain->strays[0].unit == late && captain->strays[0].lost);
    T_ASSERT(captain->fresh && !captain->full && !captain->foe);
    T_FEQ(captain->at.x, saved.at.x, 0.001f);
    T_FEQ(captain->pace, saved.pace, 0.001f);
    T_FEQ(captain->home_widget.x, saved.home_widget.x, 0.001f);
    T_NE(G_GetCurrentOrderId(late), G_OrderId("AImove"));
    capt_run(1000);
    T_EQ(G_GetCurrentOrderId(late), G_OrderId("AImove"));
    T_ASSERT(IS_ARRAY_EMPTY(captain->strays));
    /* a group of three at 71/92 of its slowest member's speed until this second's end, and a frame's step more or less */
    T_FEQ(captain->at.x, saved.at.x + late->unitinfo.MoveSpeed * 71 / 92, 20.0f);
    G_BotShutdown();
}

/* A fight is the captain's own as well: whom it took, since when nobody struck, whether its side is the weaker one, where
 * its script sent it meanwhile and with which order its group goes on afterwards. */
TEST(wc3_bot_save, a_captain_fights_on_after_a_load) {
    cstring_t file = Test_TempPath("bot-captain-fight.bin");
    player_t *player = capt_camp(2);
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *foe = capt_unit(CAPT_BASE + 300, 0, CAPT_FOE);
    capt_run(2000);
    T_EQ(captain->foe, foe);
    G_BotCaptainAttack(player, 0, 0);
    captain->weak = captain->homeward = true; /* by hand: one Footman is no match for two, and nobody called them home */
    botCaptain_t const saved = *captain;
    T_ASSERT(saved.apart && saved.blow > saved.turned && saved.turned);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_NULL(captain->foe);
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(captain->foe, foe);
    T_EQ(captain->foe_born, foe->spawn_time);
    T_FEQ(captain->foe_at.x, saved.foe_at.x, 0.001f);
    T_EQ(captain->blow, saved.blow);
    T_EQ(captain->turned, saved.turned);
    T_ASSERT(captain->apart && captain->weak && captain->homeward && G_BotCaptainInCombat(player, true));
    G_SetHealth(foe, 0);
    unit_die(foe, NULL);
    T_ASSERT(!G_BotCaptainInCombat(player, true));
    G_BotShutdown();
}
#endif
