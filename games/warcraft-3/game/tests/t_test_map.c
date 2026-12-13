#ifdef BZ_TESTS
/*
 * t_test_map.c - the switches the editor's Test Map starts the game with (g_test_map.c, games/warcraft-3/common/
 * w3_testmap.h, docs/editor/test-map-options.md): each slot's control and race, fog of war off, no victory or defeat,
 * and the map script's DisplayText lines on stderr for the editor's Play tab.
 */
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/w3_testmap.h"

void reset_entities(void);
void setup_test_world(void);

static __typeof__(gi.CvarString) tm_old_cvar;
static cstring_t tm_players, tm_reveal, tm_novicdef, tm_log;

static cstring_t tm_cvar(cstring_t name, cstring_t def) {
    if (!strcmp(name, W3_TEST_PLAYERS)) return tm_players;
    if (!strcmp(name, W3_TEST_REVEAL)) return tm_reveal;
    if (!strcmp(name, W3_TEST_NOVICDEF)) return tm_novicdef;
    if (!strcmp(name, W3_TEST_LOG)) return tm_log;
    return tm_old_cvar(name, def);
}

/* A melee-shaped map of four User slots, the last a computer by default, resolved with the switches given. */
static mapInfo_t *tm_launch(cstring_t players, cstring_t reveal, cstring_t novicdef) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = 0; /* adjustable: no fixed player settings */
    FOR_LOOP(i, 4) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    info->players[3].playerType = kPlayerTypeComputer;
    tm_players = players, tm_reveal = reveal, tm_novicdef = novicdef, tm_log = "";
    tm_old_cvar = gi.CvarString, gi.CvarString = tm_cvar;
    G_ResolveMapPlayers(info);
    FOR_LOOP(i, 4) G_InitMapPlayer(g_edicts + i, info, i);
    return info;
}

static void tm_end(void) { gi.CvarString = tm_old_cvar; }

TEST(wc3_test_map, players_take_each_slots_control_and_race) {
    mapInfo_t const *info = tm_launch("c2,n0,u4,c0", "", "");
    T_EQ(info->players[2].playerType, kPlayerTypeHuman);
    T_EQ(info->players[2].playerRace, kPlayerRaceNightElf);
    T_EQ(game.clients[2].ps.race, kPlayerRaceNightElf);
    T_EQ(info->players[0].playerType, kPlayerTypeComputer);
    T_ASSERT(info->players[0].directOpponent);
    T_EQ(game.clients[0].ps.race, kPlayerRaceOrc);
    T_EQ(info->players[1].playerType, kPlayerTypeNone);
    T_EQ(info->players[3].playerType, kPlayerTypeComputer);
    T_ASSERT(info->players[3].directOpponent);
    T_ASSERT(game.clients[3].ps.race >= kPlayerRaceHuman && game.clients[3].ps.race <= kPlayerRaceNightElf);
    tm_end();
}

/* Two users, a letter it does not know or none: the whole switch is refused (logged) and Test Map's own seating plays,
 * the first User slot against one Normal computer. */
TEST(wc3_test_map, players_without_one_user_are_refused) {
    static cstring_t const bad[] = { "u0,u1", "c0,c1", "u0,x1", "u9" };
    FOR_LOOP(i, sizeof(bad) / sizeof(*bad)) {
        mapInfo_t const *info = tm_launch(bad[i], "", "");
        T_EQ(info->players[0].playerType, kPlayerTypeHuman);
        T_EQ(info->players[1].playerType, kPlayerTypeComputer);
        T_EQ(info->players[2].playerType, kPlayerTypeNone);
        tm_end();
    }
}

/* Disable Fog of War is iseedeadpeople for the user; Disable Victory/Defeat is itvexesme and strengthandhonor. The
 * computer gets neither. */
TEST(wc3_test_map, reveal_and_no_victory_defeat_are_the_users_cheats) {
    tm_launch("u0,c0", "1", "1");
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].chat_cheats = game.clients[1].chat_cheats = 0;
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    G_TestMapStart();
    T_ASSERT(game.clients[0].ps.rdflags & RDF_NOFOG);
    T_ASSERT(game.clients[0].ps.rdflags & RDF_NOFOGMASK);
    T_EQ(game.clients[0].chat_cheats, (uint32_t)(CHAT_CHEAT_SEE_ALL | CHAT_CHEAT_NO_VICTORY | CHAT_CHEAT_NO_DEFEAT));
    T_EQ(game.clients[1].chat_cheats, 0u);
    tm_end();

    tm_launch("u0,c0", "", "");
    game.clients[0].chat_cheats = 0;
    G_TestMapStart();
    T_EQ(game.clients[0].chat_cheats, 0u);
    tm_end();
}

/* With the log switch on a DisplayText line names its text and the script function that showed it, so the editor can
 * open the trigger; off, nothing is written. */
TEST(wc3_test_map, display_text_lines_name_the_function) {
    char line[256];
    tm_launch("", "", "");
    T_ASSERT(!G_TestMapTextLine(line, sizeof(line), "Hello", "Trig_Hello_Actions"));
    tm_log = "1";
    T_ASSERT(G_TestMapTextLine(line, sizeof(line), "Hello", "Trig_Hello_Actions"));
    T_STREQ(line, W3_TEST_TEXT "Hello (in Trig_Hello_Actions)");
    T_ASSERT(G_TestMapTextLine(line, sizeof(line), "Two\nlines", NULL));
    T_STREQ(line, W3_TEST_TEXT "Two lines");
    tm_end();
}
#endif
