#ifdef BZ_TESTS
/*
 * t_test_map_prefs.c - the switches of the editor's Preferences > Test Map (g_test_map.c, w3_testmap.h,
 * docs/editor/preferences.md): the difficulty a test plays at, a random seed instead of the fixed one, and the
 * player profile's name for the user.
 */
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/w3_testmap.h"

void reset_entities(void);
void setup_test_world(void);

static __typeof__(gi.CvarString) tp_old_cvar;
static cstring_t tp_difficulty, tp_seed, tp_profile;

static cstring_t tp_cvar(cstring_t name, cstring_t def) {
    if (!strcmp(name, W3_TEST_DIFFICULTY)) return tp_difficulty;
    if (!strcmp(name, W3_TEST_FIXEDSEED)) return tp_seed;
    if (!strcmp(name, W3_TEST_PROFILE)) return tp_profile;
    return tp_old_cvar(name, def);
}

static void tp_set(cstring_t difficulty, cstring_t seed, cstring_t profile) {
    tp_difficulty = difficulty, tp_seed = seed, tp_profile = profile;
    tp_old_cvar = gi.CvarString, gi.CvarString = tp_cvar;
}

static void tp_end(void) { gi.CvarString = tp_old_cvar; }

/* A melee-shaped map of two User slots, started as a direct launch up to its random seed (the players' races draw
 * from it next, with players). */
static mapInfo_t *tp_launch(bool players) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = 0;
    FOR_LOOP(i, 2) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    G_ResolveMapPlayers(info);
    G_GameOptionsInitMap(info);
    FOR_LOOP(i, players ? 2 : 0) G_InitMapPlayer(g_edicts + i, info, i);
    return info;
}

/* Difficulty Level: a map that is no campaign's plays at the switch's, Hard here, instead of Normal. */
TEST(wc3_test_map_prefs, difficulty_sets_the_games) {
    tp_set("", "", "");
    T_EQ(G_StartDifficulty("Maps\\Test\\Melee.w3x"), (uint32_t)WC3_CAMPAIGN_DIFFICULTY_NORMAL);
    tp_end();
    tp_set("2", "", "");
    T_EQ(G_StartDifficulty("Maps\\Test\\Melee.w3x"), (uint32_t)WC3_CAMPAIGN_DIFFICULTY_HARD);
    tp_end();
}

/* Use Fixed Random Seed: on (or no switch) the direct launch's 'war3' and MAP_LOCK_RANDOM_SEED; off, another seed
 * and no lock. */
TEST(wc3_test_map_prefs, fixed_seed_off_draws_another) {
    tp_set("", "", "");
    tp_launch(false);
    T_EQ(level.setup.random_value, 0x77617233u);
    T_ASSERT(level.setup.map_flags & WC3_MAP_LOCK_RANDOM_SEED);
    tp_end();
    tp_set("", "0", "");
    tp_launch(false);
    T_ASSERT(level.setup.direct_random);
    T_ASSERT(level.setup.random_value != 0x77617233u);
    T_ASSERT(!(level.setup.map_flags & WC3_MAP_LOCK_RANDOM_SEED));
    tp_end();
}

/* Player Profile: the user plays under the profile's name; the other slot keeps the map's. */
TEST(wc3_test_map_prefs, profile_names_the_user) {
    tp_set("", "", "Tester");
    tp_launch(true);
    T_STREQ(game.clients[0].ps.name, "Tester");
    T_ASSERT(!game.clients[1].ps.name || strcmp(game.clients[1].ps.name, "Tester"));
    tp_end();
}
#endif
