#ifdef BZ_TESTS
/*
 * What a computer's GetUpgradeLevel and its two prices read (#3016), with the numbers 1.29.2 gives in
 * tools/parity/probes/upgrade-level.j. test_upgrade_level.ai answers each command in player 3's gold and lumber and in
 * player 4's lumber: the level, the gold price and the lumber price.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

enum {
    ULV_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    ULV_SWORDS = MAKEFOURCC('R','h','m','e'),
};

void reset_entities(void);
void setup_test_world(void);

/* What the script reads now, as "level gold/lumber". */
static cstring_t ulv_reads(void) {
    static char text[64];
    T_ASSERT(G_BotPushCommand(&game.clients[ULV_PLAYER].ps, 1, (int32_t)jass_rawcode_swap(ULV_SWORDS)));
    level.time += FRAMETIME;
    G_BotRunFrame();
    T_ASSERT(level.bots[ULV_PLAYER].vm && !jass_rterror_pending(level.bots[ULV_PLAYER].vm));
    snprintf(text, sizeof(text), "%u %u/%u", (unsigned)game.clients[3].ps.stats[PLAYERSTATE_RESOURCE_GOLD],
             (unsigned)game.clients[3].ps.stats[PLAYERSTATE_RESOURCE_LUMBER],
             (unsigned)game.clients[4].ps.stats[PLAYERSTATE_RESOURCE_LUMBER]);
    return text;
}

/* common.ai's StartUpgrade is done once the level is reached, so a level under way must count from its first pass on. */
TEST(wc3_ai_upgrade_level, a_research_under_way_counts_and_moves_the_prices_on) {
    gameClient_t *client = &game.clients[ULV_PLAYER];

    reset_entities();
    setup_test_world();
    client->ps.number = ULV_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    T_ASSERT(G_BotStart(&client->ps, "test_upgrade_level.ai", BOT_MELEE));
    G_BotRunFrame();
    T_STREQ(ulv_reads(), "0 100/50");
    G_AddPlayerTechInProgress(client, ULV_SWORDS, 1);
    T_STREQ(ulv_reads(), "1 175/175");
    G_AddPlayerTechInProgress(client, ULV_SWORDS, -1); /* cancelled, or its building died */
    T_STREQ(ulv_reads(), "0 100/50");
    G_SetPlayerTechResearched(client, ULV_SWORDS, 2);
    G_AddPlayerTechInProgress(client, ULV_SWORDS, 1);
    T_STREQ(ulv_reads(), "3 325/425");
    G_AddPlayerTechInProgress(client, ULV_SWORDS, -1);
    G_SetPlayerTechResearched(client, ULV_SWORDS, 3); /* the last level: the price goes on */
    T_STREQ(ulv_reads(), "3 325/425");

    G_BotStop(ULV_PLAYER);
    memset(client->tech, 0, sizeof(client->tech));
    game.clients[3].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = game.clients[3].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    game.clients[4].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
}
#endif
