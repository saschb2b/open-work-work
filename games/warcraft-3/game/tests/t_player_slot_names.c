/*
 * t_player_slot_names.c — the name a launched player has, for the map launch test of empty slots' names
 * (process_map_launch.names_of_empty_slots_are_player_and_their_number, games/warcraft-3/tests/test_map_launch_names.c).
 */
#ifdef BZ_TESTS

#include "../g_local.h"
#include "jass/jass.h"

/* The launched player's name as GetPlayerName answers it before a script renames it (G_InitMapPlayer's jass.name).
 * False unless main() ran without a JASS runtime error. */
bool G_TestLaunchedName(uint32_t number, char *name, size_t size) {
    if (number >= MAX_PLAYERS || !level.vm || jass_rterror_pending(level.vm)) return false;
    snprintf(name, size, "%s", G_GetPlayerClientByNumber(number)->jass.name);
    return true;
}

#endif /* BZ_TESTS */
