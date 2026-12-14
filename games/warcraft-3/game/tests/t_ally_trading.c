#ifdef BZ_TESTS
/* Server-authoritative ally resource trading in the F11 Allies dialog,
 * controlled by Units\MiscGame.txt / war3mapMisc.txt TradingIncSmall and
 * TradingIncLarge (0 disables trading). */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

TEST(wc3_ally_trading, stages_and_transfers_resources_honoring_trading_inc_and_alliances) {
    float old_small = game.constants.tradingIncSmall;
    float old_large = game.constants.tradingIncLarge;
    mapInfo_t const *old_mapinfo;
    mapInfo_t fake_mapinfo = { 0 };
    edict_t *p0, *p1, *p2;

    reset_entities();
    setup_test_world();
    old_mapinfo = level.mapinfo;
    /* Three humans: the Allies dialog is a multiplayer game's (#1873). */
    FOR_LOOP(i, 3) fake_mapinfo.players[i].used = true, fake_mapinfo.players[i].playerType = kPlayerTypeHuman;
    level.mapinfo = &fake_mapinfo;
    p0 = G_GetPlayerEntityByNumber(0);
    p1 = G_GetPlayerEntityByNumber(1);
    p2 = G_GetPlayerEntityByNumber(2);
    T_NOT_NULL(p0); T_NOT_NULL(p1); T_NOT_NULL(p2);
    p0->client->connected = true; p0->client->ps.name = "Red";
    p1->client->connected = true; p1->client->ps.name = "Blue";
    p2->client->connected = true; p2->client->ps.name = "Teal";

    /* Mutual allies: p0 <-> p1; enemy: p2. */
    G_SetPlayerAlliance(&p0->client->ps, &p1->client->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&p1->client->ps, &p0->client->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&p0->client->ps, &p2->client->ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&p2->client->ps, &p0->client->ps, ALLIANCE_PASSIVE, false);

    p0->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 350;
    p0->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 150;
    p1->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 50;
    p1->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 25;

    /* 1. Default increments (100 small / 200 large): stage small + large gold (300) and clamped lumber (150). */
    game.constants.tradingIncSmall = 100.0f;
    game.constants.tradingIncLarge = 200.0f;
    UI_ShowAllies(p0);
    UI_AlliesTrade(p0, 1, false, false); /* +100 gold */
    UI_AlliesTrade(p0, 1, false, true);  /* +200 gold -> 300 */
    UI_AlliesTrade(p0, 1, true, true);   /* +200 lumber clamped to 150 */
    UI_AlliesTrade(p0, 2, false, false); /* enemy: rejected */
    UI_AlliesAccept(p0);
    T_EQ(p0->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 50u);
    T_EQ(p1->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 350u);
    T_EQ(p0->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0u);
    T_EQ(p1->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 175u);
    T_EQ(p2->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0u);

    /* 2. Cancel discards staged trades without transferring. */
    p0->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    UI_ShowAllies(p0);
    UI_AlliesTrade(p0, 1, false, false);
    UI_AlliesCancel(p0);
    UI_AlliesAccept(p0);
    T_EQ(p0->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 200u);
    T_EQ(p1->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 350u);

    /* 3. TradingIncSmall=0 disables resource trading completely. */
    game.constants.tradingIncSmall = 0.0f;
    game.constants.tradingIncLarge = 0.0f;
    UI_ShowAllies(p0);
    UI_AlliesTrade(p0, 1, false, false);
    UI_AlliesAccept(p0);
    T_EQ(p0->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 200u);
    T_EQ(p1->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 350u);

    level.mapinfo = old_mapinfo;
    game.constants.tradingIncSmall = old_small;
    game.constants.tradingIncLarge = old_large;
}
#endif
