#ifdef BZ_TESTS
/*
 * t_test_map_slots.c - a Test Map slot's Team, Color, Handicap and AI Difficulty (g_test_map.c, W3_TEST_PLAYERS'
 * long words in games/warcraft-3/common/w3_testmap.h, docs/editor/test-map-options.md): each seated player takes
 * them as a lobby slot gives them, teammates are allied, and a word out of range refuses the whole switch.
 */
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/w3_testmap.h"

void reset_entities(void);
void setup_test_world(void);

static __typeof__(gi.CvarString) ts_old_cvar;
static cstring_t ts_players;

static cstring_t ts_cvar(cstring_t name, cstring_t def) {
    return !strcmp(name, W3_TEST_PLAYERS) ? ts_players : ts_old_cvar(name, def);
}

/* A melee map of four User slots in one force, as World Editor saves a melee map, resolved with the players given, up
 * to the teams config() leaves (G_GameOptionsAfterConfig). */
static mapInfo_t *ts_launch(cstring_t players) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = melee_map;
    FOR_LOOP(i, 4) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    FOR_LOOP(i, info->num_teams) info->teams[i].playerMasks = i ? 0 : 0xf;
    ts_players = players;
    ts_old_cvar = gi.CvarString, gi.CvarString = ts_cvar;
    G_ResolveMapPlayers(info);
    FOR_LOOP(i, 4) G_InitMapPlayer(g_edicts + i, info, i);
    G_GameOptionsAfterConfig();
    gi.CvarString = ts_old_cvar;
    return info;
}

/* The user on Team 3 in Teal at 80%, an Insane Orc computer with it, a Newbie computer alone on Team 2 in Pink. */
TEST(wc3_test_map_slots, long_words_seat_team_color_handicap_and_difficulty) {
    mapInfo_t const *info = ts_launch("u0:2:2:80:1,c2:2:5:100:2,n0,c0:1:7:50:0");
    gameClient_t const *c = game.clients;
    T_EQ(info->players[0].playerType, kPlayerTypeHuman);
    T_EQ(c[0].ps.team, 2u);
    T_EQ(c[1].ps.team, 2u);
    T_EQ(c[3].ps.team, 1u);
    T_EQ(c[0].ps.color, 2u);
    T_EQ(c[3].ps.color, 7u);
    T_ASSERT(fabsf(c[0].jass.handicap - 0.8f) < 1e-6f); /* 80 * 0.01f, SetPlayerHandicapBJ's multiplier */
    T_EQ(c[3].jass.handicap, 0.5f);
    T_EQ(c[1].jass.ai_difficulty, (uint32_t)WC3_AI_DIFFICULTY_INSANE);
    T_EQ(c[3].jass.ai_difficulty, (uint32_t)WC3_AI_DIFFICULTY_NEWBIE);
    T_ASSERT(level.alliances[0][1] & (1u << ALLIANCE_PASSIVE));
    T_ASSERT(level.alliances[1][0] & (1u << ALLIANCE_PASSIVE));
    T_ASSERT(!(level.alliances[0][3] & (1u << ALLIANCE_PASSIVE)));
}

/* Short words keep Test Map's own teams: the user's force, the computer on Team 2, at 100% and Normal. */
TEST(wc3_test_map_slots, short_words_keep_the_games_own_teams) {
    ts_launch("u0,c2,n0,n0");
    T_EQ(game.clients[0].ps.team, 0u);
    T_EQ(game.clients[1].ps.team, 1u);
    T_EQ(game.clients[1].jass.handicap, 1.0f);
    T_EQ(game.clients[1].jass.ai_difficulty, (uint32_t)WC3_AI_DIFFICULTY_NORMAL);
}

/* Past 1.29.2's three levels stand our own two, Hard and Master. */
TEST(wc3_test_map_slots, long_words_seat_our_own_levels) {
    ts_launch("u0:0:0:100:1,c1:1:1:100:3,c2:2:2:100:4,n0");
    T_EQ(game.clients[1].jass.ai_difficulty, (uint32_t)WC3_AI_DIFFICULTY_HARD);
    T_EQ(game.clients[2].jass.ai_difficulty, (uint32_t)WC3_AI_DIFFICULTY_MASTER);
}

/* A team, colour, handicap or difficulty out of range (past 4, a Master), or a long word cut short, refuses the switch
 * (logged): Test Map's own seating plays, the first User slot against one Normal computer. */
TEST(wc3_test_map_slots, long_words_out_of_range_are_refused) {
    static cstring_t const bad[] = { "u0:24:0:100:1", "u0:0:24:100:1", "u0:0:0:0:1", "u0:0:0:101:1", "u0:0:0:100:5",
                                     "u0:0:0:100", "u0:0:0:100:1x" };
    FOR_LOOP(i, sizeof(bad) / sizeof(*bad)) {
        mapInfo_t const *info = ts_launch(bad[i]);
        T_EQ(info->players[0].playerType, kPlayerTypeHuman);
        T_EQ(info->players[1].playerType, kPlayerTypeComputer);
        T_EQ(game.clients[0].ps.color, 0u);
    }
}
#endif
