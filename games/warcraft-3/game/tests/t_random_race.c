/*
 * t_random_race.c — the race a launched player plays, for the map launch test of Random lobby slots
 * (process_map_launch.random_race_*, games/warcraft-3/tests/test_map_launch.c).
 */
#ifdef BZ_TESTS

#include "../g_local.h"
#include "jass/jass.h"

#define TEST_RACE_PREF_RANDOM 32 // RACE_PREF_RANDOM's value in common.j; the preference a Random slot keeps

/* The launched player's race as GetPlayerRace answers it, the race its loading screen shows (the map player's), and
 * whether IsPlayerRacePrefSet(RACE_PREF_RANDOM) holds. False unless main() ran without a JASS runtime error. */
bool G_TestLaunchedRace(uint32_t number, uint32_t *race, uint32_t *shown, bool *random) {
    gameClient_t const *client;
    if (number >= MAX_PLAYERS || !level.vm || jass_rterror_pending(level.vm)) return false;
    client = G_GetPlayerClientByNumber(number);
    *race = client->ps.race;
    *shown = client->mapplayer ? client->mapplayer->playerRace : kPlayerRaceNone;
    *random = client->jass.race_pref & TEST_RACE_PREF_RANDOM;
    return true;
}

#endif /* BZ_TESTS */
