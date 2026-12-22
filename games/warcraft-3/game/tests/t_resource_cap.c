#ifdef BZ_TESTS
/* Gold and lumber reach Warcraft III 1.29.2's cap, 9999999: every retail path that changes either one (SetPlayerState
 * at 0x4a9800, the adding path at 0x4bde70, income at 0x4b59b0) stores tenths clamped to [0, 99999990]. The stats
 * were 16-bit and stopped at 65535, so X Hero Siege's 50000-gold Special Event was cut short. The values are set
 * through variables: a 16-bit stat cannot hold them, and the assertions show what it kept. */
#include "test.h"
#include "units/income.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

/* A map's script sets gold and lumber past 65535 and past the cap; only those two states are clamped. */
TEST(wc3_resource_cap, set_player_state_holds_gold_and_lumber_up_to_retails_cap) {
    gameClient_t *gc = game.clients;

    setup_test_world();
    gc->ps.number = 0;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 23073 + 50000)\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + 50000)\n"
        "endfunction\n"));
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 73073);
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 123073);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 12000000)\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, -5)\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_GOLD_GATHERED, 12000000)\n"
        "endfunction\n"));
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 9999999);
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0);
    T_EQ(gc->ps.stats[PLAYERSTATE_GOLD_GATHERED], 12000000);
}

/* Mined gold and lumber stop at the cap instead of wrapping round. */
TEST(wc3_resource_cap, mined_income_stops_at_retails_cap) {
    gameClient_t *gc = game.clients;
    uint32_t gold = 9999990, lumber = 70000;
    edict_t *peasant;

    setup_test_world();
    peasant = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    peasant->s.player = 0;
    gc->ps.number = 0;
    gc->ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = gc->ps.stats[PLAYERSTATE_LUMBER_UPKEEP_RATE] = 100;
    gc->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold;
    gc->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = lumber;
    G_CreditResourceIncome(&gc->ps, peasant, PLAYERSTATE_RESOURCE_GOLD, 10);
    G_CreditResourceIncome(&gc->ps, peasant, PLAYERSTATE_RESOURCE_LUMBER, 10);
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 9999999);
    T_EQ(gc->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 70010);
}

/* A save keeps gold and lumber past 65535 (save version 176). */
TEST(wc3_save, gold_and_lumber_past_65535_round_trip) {
    PATHSTR filename;
    uint32_t gold = 9999999, lumber = 123456;

    strlcpy(filename, Test_TempPath("wc3-resource-cap-save.bin"), sizeof(filename));
    setup_test_world();
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = lumber;
    T_ASSERT(WriteGame(filename));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(ReadGame(filename));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 9999999);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 123456);
}
#endif
