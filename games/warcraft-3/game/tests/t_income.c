#ifdef BZ_TESTS

/* #2139: gold and lumber that come in, as 1.29.2 counts them. insane-income.j has what each kind of player gathers,
 * upkeep-gains.j which gains upkeep taxes and which counters they reach (docs/games/warcraft-3/food-and-upkeep.md). */

#include "t_gain_text.h"
#include "core/map_control.h"
#include "units/income.h"

/* Player 0 with nothing yet, of whose gold upkeep leaves `kept` of 100. */
static gameClient_t *inc_client(uint32_t kept) {
    gameClient_t *client = game.clients;
    setup_test_world();
    client->ps.number = 0;
    client->jass.controller = MAP_CONTROL_USER;
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_NORMAL;
    memset(client->jass.tenths, 0, sizeof(client->jass.tenths));
    memset(&client->score, 0, sizeof(client->score));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    client->ps.stats[PLAYERSTATE_GOLD_GATHERED] = client->ps.stats[PLAYERSTATE_LUMBER_GATHERED] = 0;
    client->ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = kept;
    client->ps.stats[PLAYERSTATE_LUMBER_UPKEEP_RATE] = 100;
    return client;
}

static int32_t inc_gather(gameClient_t *client, int32_t gold) {
    return G_CreditResourceIncome(&client->ps, NULL, PLAYERSTATE_RESOURCE_GOLD, gold);
}

/* The gold owned, gathered, mined, mined after upkeep and lost to it: the probes' columns. */
static cstring_t inc_counts(gameClient_t const *client) {
    static char text[64];
    uint32_t const *score = client->score.values;
    snprintf(text, sizeof(text), "%u %u %u %u %u", client->ps.stats[PLAYERSTATE_RESOURCE_GOLD],
        client->ps.stats[PLAYERSTATE_GOLD_GATHERED], score[WC3_PLAYER_SCORE_GOLD_MINED_TOTAL],
        score[WC3_PLAYER_SCORE_GOLD_MINED_UPKEEP], score[WC3_PLAYER_SCORE_GOLD_LOST_UPKEEP]);
    return text;
}

/* An Insane computer gets twice what its workers bring, before upkeep and in every counter. Nobody else does: the level
 * of a user's slot is a leftover of the lobby's. */
TEST(wc3_income, an_insane_computer_gathers_twice) {
    static struct { uint32_t control, level, kept; cstring_t counts; } const rows[] = {
        { MAP_CONTROL_COMPUTER, WC3_AI_DIFFICULTY_INSANE, 100, "20 20 20 20 0" },
        { MAP_CONTROL_COMPUTER, WC3_AI_DIFFICULTY_INSANE, 70, "14 14 20 14 6" },
        { MAP_CONTROL_COMPUTER, WC3_AI_DIFFICULTY_INSANE, 40, "8 8 20 8 12" },
        { MAP_CONTROL_COMPUTER, WC3_AI_DIFFICULTY_NORMAL, 70, "7 7 10 7 3" },
        { MAP_CONTROL_COMPUTER, WC3_AI_DIFFICULTY_NEWBIE, 100, "10 10 10 10 0" },
        { MAP_CONTROL_USER, WC3_AI_DIFFICULTY_INSANE, 40, "4 4 10 4 6" },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        gameClient_t *client = inc_client(rows[i].kept);
        client->jass.controller = rows[i].control;
        client->jass.ai_difficulty = rows[i].level;
        inc_gather(client, 10);
        T_STREQ(inc_counts(client), rows[i].counts);
        G_CreditResourceIncome(&client->ps, NULL, PLAYERSTATE_RESOURCE_LUMBER, 20);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], i < 3 ? 40 : 20);
        T_EQ(client->score.values[WC3_PLAYER_SCORE_LUMBER_TOTAL], i < 3 ? 40 : 20);
    }
}

/* Low Upkeep leaves 58.8 of 84 gold. 1.29.2 keeps the tenths for the next gain, and a script that sets the gold clears
 * them. Ours dropped them each time. */
TEST(wc3_income, the_tenths_that_upkeep_leaves_are_kept) {
    static int32_t const gains[] = { 58, 59, 59, 59, 59 };
    gameClient_t *client = inc_client(70);
    T_EQ(inc_gather(client, 84), 58);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)\nendfunction\n"));
    FOR_LOOP(i, 5) T_EQ(inc_gather(client, 84), gains[i]);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 294);
    client->ps.stats[PLAYERSTATE_LUMBER_UPKEEP_RATE] = 75;
    FOR_LOOP(i, 2) G_CreditResourceIncome(&client->ps, NULL, PLAYERSTATE_RESOURCE_LUMBER, 2);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 3);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 294);
}

/* Nor does a gain past the cap leave a tenth behind. */
TEST(wc3_income, the_cap_takes_the_tenths_too) {
    gameClient_t *client = inc_client(70);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = RESOURCE_MAX - 1;
    inc_gather(client, 84);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], RESOURCE_MAX);
    T_EQ(client->jass.tenths[0], 0);
}

/* What is gathered shows what upkeep leaves of it: "+7" over a Peasant at Low Upkeep (input-gain-text.j). */
TEST(wc3_income, the_text_of_what_is_gathered_is_what_came_in) {
    gameClient_t *client = inc_client(70);
    edict_t *peasant = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    gtx_begin();
    G_CreditResourceIncome(&client->ps, peasant, PLAYERSTATE_RESOURCE_GOLD, 10);
    T_STREQ(gtx_end(), "+7");
}

/* A bounty pays upkeep but is not gathered: nobody's is doubled, and no counter moves. It came in full. The text is all
 * of its gold, in 1.29.2 "+60" with 42 in (input-gain-text.j); its lumber shows none (#2903). */
TEST(wc3_income, upkeep_taxes_a_bounty_which_is_not_gathered) {
    static UnitBalance_t const bounty = { .goldBountyBase = 60, .lumberBountyBase = 5, .maxHealth = 100.0f };
    gameClient_t *client = inc_client(70);
    edict_t *killer = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0), *victim = alloc_test_unit(MAKEFOURCC('n','o','g','l'), 128, 0);
    victim->s.player = 1;
    victim->data.UnitBalance = &bounty;
    game.clients[1].ps.number = 1;
    game.clients[1].ps.stats[PLAYERSTATE_GIVES_BOUNTY] = 1;
    client->jass.controller = MAP_CONTROL_COMPUTER;
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_INSANE;
    gtx_begin();
    G_AwardKillBounty(victim, killer);
    T_STREQ(gtx_end(), "+60");
    T_STREQ(inc_counts(client), "42 0 0 0 0");
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 5);
    T_EQ(client->score.values[WC3_PLAYER_SCORE_LUMBER_TOTAL], 0);
}

/* AdjustPlayerStateBJ adds to the gathered gold of the player it pays. 1.29.2 adds the same to both mined counters, ours
 * wrote the sum over the one before upkeep and left the other alone. */
TEST(wc3_income, a_script_that_adds_to_the_gathered_gold_adds_to_the_mined) {
    gameClient_t *client = inc_client(70);
    inc_gather(client, 10);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call SetPlayerState(Player(0), PLAYER_STATE_GOLD_GATHERED, GetPlayerState(Player(0), PLAYER_STATE_GOLD_GATHERED) + 100)\n"
                           "endfunction\n"));
    T_STREQ(inc_counts(client), "7 107 110 107 3");
}

/* The tenths are in a save (version 327). */
TEST(wc3_save, tenths_of_gold_round_trip) {
    PATHSTR filename;
    gameClient_t *client = inc_client(70);
    strlcpy(filename, Test_TempPath("wc3-income-tenths.bin"), sizeof(filename));
    inc_gather(client, 84);
    T_ASSERT(WriteGame(filename));
    client->jass.tenths[0] = 0;
    T_ASSERT(ReadGame(filename));
    T_EQ(inc_gather(client, 84), 59);
}
#endif
