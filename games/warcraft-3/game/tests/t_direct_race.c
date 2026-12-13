#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);

/* Monolith has four User slots set to Random and named Night Elf computers. A variant sets slot 0 to Orc. */
static void direct_race_launch(bool fixed, playerRace_t local) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = use_custom_forces | (fixed ? fixed_player_setting_for_custom_forces : 0);
    FOR_LOOP(i, 5) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    info->players[0].playerRace = local;
    info->players[4].playerType = kPlayerTypeComputer;
    info->players[4].playerRace = kPlayerRaceNightElf;
    G_ResolveMapPlayers(info);
    FOR_LOOP(i, 5) G_InitMapPlayer(g_edicts + i, info, i);
}

static void direct_race_random(uint32_t number) {
    gameClient_t const *client = game.clients + number;
    T_ASSERT(client->ps.race >= kPlayerRaceHuman && client->ps.race <= kPlayerRaceNightElf);
    T_EQ(client->jass.race_pref, 32u);
    T_EQ(client->mapplayer->playerRace, kPlayerRaceNone);
}

TEST(wc3_direct_race, fixed_monolith_draws_random_slots_and_keeps_fixed_races) {
    direct_race_launch(true, kPlayerRaceNone);
    direct_race_random(0);
    direct_race_random(1);
    T_EQ(game.clients[1].mapplayer->playerType, kPlayerTypeNone);
    T_EQ(game.clients[4].ps.race, kPlayerRaceNightElf);
    T_EQ(game.clients[4].jass.race_pref, 4u);
    direct_race_launch(true, kPlayerRaceOrc);
    T_EQ(game.clients[0].ps.race, kPlayerRaceOrc);
    T_EQ(game.clients[0].jass.race_pref, 2u);
}

TEST(wc3_direct_race, adjustable_test_map_draws_both_seats_even_with_an_authored_race) {
    direct_race_launch(false, kPlayerRaceOrc);
    direct_race_random(0);
    direct_race_random(1);
    T_EQ(game.clients[1].mapplayer->playerType, kPlayerTypeComputer);
    T_EQ(game.clients[4].mapplayer->playerType, kPlayerTypeNone);
    T_EQ(game.clients[4].ps.race, kPlayerRaceNightElf);
}
#endif
