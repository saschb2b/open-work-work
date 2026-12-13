/*
 * t_classic_map_player_numbers.c - a classic map's script numbers players as 1.29 does (#899). On two classic maps
 * (w3i version 25, one of them with 12 player slots) 1.29.2 answered Player(n) for every n 0-27 with GetPlayerId n,
 * CreateUnit made a Footman for each, PLAYER_NEUTRAL_AGGRESSIVE was 24 and PLAYER_NEUTRAL_PASSIVE 27, bj_MAX_PLAYERS
 * 24 and bj_MAX_PLAYER_SLOTS 28, and players 12-23 were empty slots
 * (tools/parity/probes/player-numbers.j). Here Player(16-23) was null and the neutrals were 12-15.
 * docs/games/warcraft-3/reforged-maps.md#player-slots
 */
#include "../g_local.h"

#ifdef BZ_TESTS
#include "shared/test.h"

bool run_test_jass_reforged(cstring_t src);
void setup_test_world(void);

static edict_t *cmpn_find_unit(uint32_t class_id, uint32_t player) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == class_id && ent->s.player == player) return ent;
    }
    return NULL;
}

TEST(wc3_classic_map_player_numbers, a_classic_map_script_numbers_players_as_1_29_does) {
    setup_test_world();
    T_EQ(MapInfo_NeutralSlot(level.mapinfo), 12u); /* the test map is a classic one */
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local integer n = 0\n"
        "  local unit u = CreateUnit(Player(20), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(u != null and GetPlayerId(GetOwningPlayer(u)) == 20, \"player 21 owns a footman\")\n"
        "  loop\n"
        "    exitwhen n > 27\n"
        "    call BJassAssert(Player(n) != null and GetPlayerId(Player(n)) == n, \"Player(\" + I2S(n) + \")\")\n"
        "    set n = n + 1\n"
        "  endloop\n"
        "  call BJassAssert(Player(28) == null, \"no player past the neutrals\")\n"
        "  call BJassAssert(PLAYER_NEUTRAL_AGGRESSIVE == 24 and PLAYER_NEUTRAL_PASSIVE == 27, \"neutrals 24 and 27\")\n"
        "  call BJassAssert(GetBJMaxPlayers() == 24 and GetBJMaxPlayerSlots() == 28, \"24 players, 28 slots\")\n"
        "  call BJassAssert(GetBJPlayerNeutralVictim() == 25 and GetBJPlayerNeutralExtra() == 26, \"victim and extra\")\n"
        "  call BJassAssert(Player(12) != Player(PLAYER_NEUTRAL_AGGRESSIVE), \"player 13 is not Neutral Hostile\")\n"
        "  call BJassAssert(GetPlayerSlotState(Player(12)) == PLAYER_SLOT_STATE_EMPTY, \"player 13 is an empty slot\")\n"
        "endfunction\n"));
    T_NOT_NULL(cmpn_find_unit(MAKEFOURCC('h','f','o','o'), 20));
}
#endif
