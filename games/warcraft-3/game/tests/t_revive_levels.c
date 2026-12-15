#ifdef BZ_TESTS
#include "t_utils.h"

/* The Paladin and Altar in tools/parity/probes/revive-levels.j. Start the producer's think on the
 * order frame, as G_RunFrame does for an order issued by a timer. */
static void rl_check(uint32_t rank, int gold, uint32_t seconds) {
    static UnitProfile_t const profile = { .revive = "1" };
    static UnitBalance_t const balance = {
        .goldCost = 425, .lumberCost = 100, .foodUsed = 5, .buildTime = 55, .strength = 22,
    };
    reset_entities();
    setup_test_world();
    stbIniCache_t old = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc,
        "[Misc]\nReviveBaseFactor=0.4\nReviveLevelFactor=0.1\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
        "ReviveMaxFactor=4\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2\n");
    gameClient_t *client = g_edicts[0].client = &game.clients[0];
    client->ps.number = 0;
    client->jass.handicap_revive = 1.0f;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 12;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    edict_t *altar = alloc_test_unit(MAKEFOURCC('h','a','l','t'), 0, 0);
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 600, 0);
    altar->s.player = hero->s.player = 0;
    altar->stand = unit_stand;
    altar->data.UnitProfile = &profile;
    hero->data.UnitBalance = &balance;
    hero->unit_state->hero.level = rank;
    hero->health.max_value = 650;
    hero->health.value = 0;
    hero->svflags |= SVF_DEADMONSTER;
    G_AddRevival(hero)->awaiting = true;
    level.time = 10000;
    T_ASSERT(G_QueueHeroRevive(altar, hero));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - gold);
    T_FEQ(G_HeroReviveTime(hero), (float)seconds, 0.001f);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 5000);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], 5);
    while (altar->build && level.time <= 125000) {
        altar->currentmove->think(altar);
        if (!altar->build) break;
        level.time += FRAMETIME;
    }
    T_EQ(level.time - 10000, seconds * 1000);
    T_ASSERT(!M_IsDead(hero));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], 5);
    reset_entities();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = old;
}

TEST(wc3_revive_levels, paladin_cost_and_finish_by_level) {
    rl_check(1, 170, 35);
    rl_check(2, 210, 70);
    rl_check(5, 340, 110);
    rl_check(10, 550, 110);
}

/* The low-cost control distinguishes rounding the price from rounding the cap. */
TEST(wc3_revive_levels, map_caps_and_short_revivals) {
    static UnitBalance_t const balance = { .goldCost = 425, .lumberCost = 100, .buildTime = 55, .strength = 22 };
    reset_entities();
    setup_test_world();
    stbIniCache_t old = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc,
        "[Misc]\nReviveBaseFactor=0.008\nReviveLevelFactor=0.22\nReviveBaseLumberFactor=0.034\n"
        "ReviveLumberLevelFactor=0.15\nReviveMaxFactor=4\nReviveTimeFactor=0.04\nReviveMaxTimeFactor=2\n"
        "HeroMaxReviveCostGold=183\nHeroMaxReviveCostLumber=28\nHeroMaxReviveTime=8\n");
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->s.player = 0;
    hero->data.UnitBalance = &balance;
    game.clients[0].jass.handicap_revive = 1.0f;
    hero->unit_state->hero.level = 1;
    T_EQ(G_HeroReviveGoldCost(hero), 0);
    T_EQ(G_HeroReviveLumberCost(hero), 0);
    T_FEQ(G_HeroReviveTime(hero), 1.0f, 0.001f);
    hero->unit_state->hero.level = 2;
    T_EQ(G_HeroReviveGoldCost(hero), 95);
    T_EQ(G_HeroReviveLumberCost(hero), 15);
    T_FEQ(G_HeroReviveTime(hero), 1.0f, 0.001f);
    hero->unit_state->hero.level = 3;
    T_EQ(G_HeroReviveGoldCost(hero), 183);
    T_EQ(G_HeroReviveLumberCost(hero), 28);
    T_FEQ(G_HeroReviveTime(hero), 5.0f, 0.001f);
    reset_entities();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = old;
}
#endif
