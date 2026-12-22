#ifdef BZ_TESTS
/* The food limit and the upkeep levels a game starts with. No retail 1.29.2 text table sets FoodCeiling, UpkeepUsage,
 * UpkeepGoldTax or UpkeepLumberTax, so these tests run the constants' initialisation against a Misc cache without
 * them (the retail case) and against one that sets them (a map's war3mapMisc.txt). */
#include "test.h"
#include "units/income.h"

static cstring_t upkeep_roc_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "0" : fallback; }
static cstring_t upkeep_tft_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "1" : fallback; }

/* Reads the food constants from a Misc cache holding only `text`, as a map load does after it loaded the Misc
 * tables. reset_test_state puts game.constants back before the next test. */
static bool upkeep_init_constants(cstring_t text, bool expansion) {
    stbIniCache_t saved = game.config.misc;
    cstring_t (*cvar)(cstring_t, cstring_t) = gi.CvarString;
    bool loaded;

    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, text);
    gi.CvarString = expansion ? upkeep_tft_cvar : upkeep_roc_cvar;
    G_InitFoodConstants();
    gi.CvarString = cvar;
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = saved;
    return loaded;
}

/* What 10 harvested units of a resource become for a player using `food`: 10 untaxed, 7 at 30% tax, 4 at 60%. */
static int32_t upkeep_income_at(int32_t food, uint32_t resource) {
    gameClient_t *client = &game.clients[0];

    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = (uint32_t)food;
    G_RecomputePlayerUpkeep(client);
    return G_CreditResourceIncome(&client->ps, NULL, resource, 10);
}

/* The Frozen Throne: a 100 food limit, Low Upkeep from 51 food (70% gold) and High Upkeep from 81 (40% gold). */
TEST(wc3_upkeep_defaults, frozen_throne_stock_values_apply_when_misc_lacks_the_keys) {
    T_ASSERT(upkeep_init_constants("[Misc]\nMaxUnitSpeed=400\n", true));
    T_EQ(game.constants.foodCeiling, 100);
    T_EQ(upkeep_income_at(50, PLAYERSTATE_RESOURCE_GOLD), 10);
    T_EQ(upkeep_income_at(51, PLAYERSTATE_RESOURCE_GOLD), 7);
    T_EQ(upkeep_income_at(80, PLAYERSTATE_RESOURCE_GOLD), 7);
    T_EQ(upkeep_income_at(81, PLAYERSTATE_RESOURCE_GOLD), 4);
    T_EQ(upkeep_income_at(100, PLAYERSTATE_RESOURCE_GOLD), 4);
    T_EQ(upkeep_income_at(81, PLAYERSTATE_RESOURCE_LUMBER), 10);
    T_EQ(G_GetPlayerUpkeepTier(&game.clients[0]), 2);
}

/* Reign of Chaos keeps its own levels in the same executable: a 90 food limit and upkeep from 41 and 71 food. */
TEST(wc3_upkeep_defaults, reign_of_chaos_stock_values_apply_when_misc_lacks_the_keys) {
    T_ASSERT(upkeep_init_constants("[Misc]\nMaxUnitSpeed=400\n", false));
    T_EQ(game.constants.foodCeiling, 90);
    T_EQ(upkeep_income_at(40, PLAYERSTATE_RESOURCE_GOLD), 10);
    T_EQ(upkeep_income_at(41, PLAYERSTATE_RESOURCE_GOLD), 7);
    T_EQ(upkeep_income_at(70, PLAYERSTATE_RESOURCE_GOLD), 7);
    T_EQ(upkeep_income_at(71, PLAYERSTATE_RESOURCE_GOLD), 4);
    T_EQ(upkeep_income_at(71, PLAYERSTATE_RESOURCE_LUMBER), 10);
}

/* A map's gameplay constants win over the stock values, each key by itself. */
TEST(wc3_upkeep_defaults, misc_values_win_over_the_stock_values) {
    cstring_t const custom = "[Misc]\nFoodCeiling=150\nUpkeepUsage=30,60,90\n"
                             "UpkeepGoldTax=0.00,0.10,0.20,0.50\nUpkeepLumberTax=0.00,0.50\n";

    T_ASSERT(upkeep_init_constants(custom, true));
    T_EQ(game.constants.foodCeiling, 150);
    T_EQ(upkeep_income_at(30, PLAYERSTATE_RESOURCE_GOLD), 10);
    T_EQ(upkeep_income_at(31, PLAYERSTATE_RESOURCE_GOLD), 9);
    T_EQ(upkeep_income_at(61, PLAYERSTATE_RESOURCE_GOLD), 8);
    T_EQ(upkeep_income_at(91, PLAYERSTATE_RESOURCE_GOLD), 5);
    T_EQ(upkeep_income_at(31, PLAYERSTATE_RESOURCE_LUMBER), 5);
}

/* Retail campaign maps switch upkeep off with UpkeepUsage=10000,... alone: the levels are the map's, the taxes and
 * the food limit stay stock. */
TEST(wc3_upkeep_defaults, map_that_only_raises_the_levels_has_no_upkeep) {
    T_ASSERT(upkeep_init_constants("[Misc]\nUpkeepUsage=10000,10000,10000,10000,10000,10000,10000,10000,10000,10000\n", true));
    T_EQ(game.constants.foodCeiling, 100);
    T_EQ(upkeep_income_at(100, PLAYERSTATE_RESOURCE_GOLD), 10);
    T_EQ(G_GetPlayerUpkeepTier(&game.clients[0]), 0);
}
#endif
