#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

/* Use map startup's controller defaults. A zeroed test client would report MAP_CONTROL_USER. */
static void jns_start(uint32_t format, uint32_t editor) {
    static mapInfo_t info;
    setup_test_world();
    info = (mapInfo_t){ .fileFormat = format, .editorVersion = editor };
    info.players[0].playerType = kPlayerTypeHuman;
    level.mapinfo = &info;
    FOR_LOOP(i, MAX_PLAYERS) G_InitMapPlayer(g_edicts + i, &info, i);
}

/* The classic probe and Map Tong Hop V49 (#1089) each have four built-in neutrals under two sets of ids. */
TEST(wc3_jass_neutral_slots, both_sets_of_ids_play) {
    jns_start(18, 6030);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 12\n"
        "  loop\n"
        "    exitwhen i == 16\n"
        "    call BJassAssert(GetHandleId(GetPlayerSlotState(Player(i))) == 1, \"playing\")\n"
        "    call BJassAssert(GetHandleId(GetPlayerSlotState(Player(i+12))) == 1, \"alias playing\")\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(GetPlayerSlotState(Player(16)) == PLAYER_SLOT_STATE_EMPTY, \"empty slot\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_neutral_slots, both_sets_of_ids_start_with_creep_control) {
    jns_start(25, 6052);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 12\n"
        "  loop\n"
        "    exitwhen i == 16\n"
        "    call BJassAssert(GetHandleId(GetPlayerController(Player(i))) == 4, \"creep\")\n"
        "    call BJassAssert(GetHandleId(GetPlayerController(Player(i+12))) == 4, \"alias creep\")\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(GetPlayerController(Player(16)) == MAP_CONTROL_NONE, \"unused slot\")\n"
        "  call SetPlayerController(Player(12), MAP_CONTROL_COMPUTER)\n"
        "  call BJassAssert(GetPlayerController(Player(24)) == MAP_CONTROL_COMPUTER, \"script override\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_neutral_slots, player_twelve_on_a_wide_map_remains_an_ordinary_slot) {
    jns_start(25, 6060);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetPlayerSlotState(Player(12)) == PLAYER_SLOT_STATE_EMPTY, \"empty player 12\")\n"
        "  call BJassAssert(GetPlayerController(Player(12)) == MAP_CONTROL_NONE, \"unused player 12\")\n"
        "endfunction\n"));
}
#endif
