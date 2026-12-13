/*
 * t_classic_map_neutral_numbers.c - a map saved before 1.29's World Editor keeps its neutrals at 12-15 in its script.
 * 1.29.2 ran tools/parity/probes/player-numbers.j on two such maps, a w3i version 18 map (editor 6030) and Map Tong
 * Hop V49 (w3i 25, editor 6052): PLAYER_NEUTRAL_AGGRESSIVE 12, PLAYER_NEUTRAL_PASSIVE 15, bj_MAX_PLAYERS 12,
 * bj_MAX_PLAYER_SLOTS 16; Player(12)-(15) the neutrals (colours 24-27, the creep controller) and Player(24)-(27) the
 * same four, ids 12-15; Player(16)-(23) empty players 16-23 that own what CreateUnit makes for them. The maps #899
 * measured the 1.29 numbering on were saved by editor 6060 (t_classic_map_player_numbers.c). Here every map took the
 * 1.29 numbering, so Tong Hop's Player(15) rings wore player 16's violet.
 * docs/games/warcraft-3/reforged-maps.md#player-slots
 */
#include "../g_local.h"

#ifdef BZ_TESTS
#include "shared/test.h"

bool run_test_jass_reforged(cstring_t src);
void setup_test_world(void);

static edict_t *cmnn_find_unit(uint32_t class_id, uint32_t player) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == class_id && ent->s.player == player) return ent;
    }
    return NULL;
}

/* One classic map's script: neutrals 12-15, the same players as 24-27, and players 16-23 empty but there. */
static void cmnn_check(mapInfo_t *info) {
    setup_test_world();
    level.mapinfo = info;
    T_EQ(MapInfo_NeutralSlot(level.mapinfo), 12u);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit h = CreateUnit(Player(12), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit u = CreateUnit(Player(20), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(PLAYER_NEUTRAL_AGGRESSIVE == 12 and PLAYER_NEUTRAL_PASSIVE == 15, \"neutrals 12 and 15\")\n"
        "  call BJassAssert(GetBJMaxPlayers() == 12 and GetBJMaxPlayerSlots() == 16, \"12 players, 16 slots\")\n"
        "  call BJassAssert(GetBJPlayerNeutralVictim() == 13 and GetBJPlayerNeutralExtra() == 14, \"victim and extra\")\n"
        "  call BJassAssert(Player(12) == Player(24) and Player(15) == Player(27), \"12-15 are the neutrals 24-27\")\n"
        "  call BJassAssert(GetPlayerId(Player(24)) == 12 and GetPlayerId(Player(27)) == 15, \"the neutrals' ids\")\n"
        "  call BJassAssert(GetPlayerId(GetOwningPlayer(h)) == 12, \"Neutral Hostile owns the footman\")\n"
        "  call CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(u != null and GetPlayerId(GetOwningPlayer(u)) == 20, \"player 21 owns a footman\")\n"
        "  call BJassAssert(GetPlayerId(Player(16)) == 16 and GetPlayerId(Player(23)) == 23, \"players 17 to 24\")\n"
        "  call BJassAssert(Player(28) == null, \"no player past the neutrals\")\n"
        "endfunction\n"));
    T_NOT_NULL(cmnn_find_unit(MAKEFOURCC('h','f','o','o'), PLAYER_NEUTRAL_AGGRESSIVE));
    T_NOT_NULL(cmnn_find_unit(MAKEFOURCC('h','f','o','o'), 20));
    T_NOT_NULL(cmnn_find_unit(MAKEFOURCC('h','p','e','a'), PLAYER_NEUTRAL_PASSIVE)); /* not player 16 */
}

TEST(wc3_classic_map_neutral_numbers, a_reign_of_chaos_map_script_has_its_neutrals_at_12_to_15) {
    static mapInfo_t roc = { .fileFormat = 18, .editorVersion = 6030 };
    cmnn_check(&roc);
}

TEST(wc3_classic_map_neutral_numbers, a_frozen_throne_map_saved_before_1_29_has_its_neutrals_at_12_to_15) {
    static mapInfo_t tft = { .fileFormat = 25, .editorVersion = 6052 };
    cmnn_check(&tft);
}

/* 1.29's World Editor (6060) saves the 24-slot layout in a format 25 w3i, as W3_NeutralSlot reads it in the editor. */
TEST(wc3_classic_map_neutral_numbers, a_map_saved_by_1_29s_editor_has_24_slots) {
    static mapInfo_t wide = { .fileFormat = 25, .editorVersion = 6060 };
    T_EQ(MapInfo_NeutralSlot(&wide), 24u);
}
#endif
