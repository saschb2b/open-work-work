#ifdef BZ_TESTS
/* Retail's melee start gives each player one "free hero" token (Blizzard.j: bj_MELEE_STARTING_HERO_TOKENS = 1,
 * SetPlayerState(whichPlayer, PLAYER_STATE_RESOURCE_HERO_TOKENS, ...)). A player holding one trains or hires a hero
 * for no gold and no lumber and the token is spent; the hero's food is still used. The token was stored and never
 * spent, so the first hero cost its full 425 gold and 100 lumber. */
#include <string.h>
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../units/stock.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define TOKEN_HERO MAKEFOURCC('H','0','t','k') // the fixture's Paladin with the retail hero price
#define TOKEN_ALTAR MAKEFOURCC('h','0','a','l') // a building that trains it
#define TOKEN_GOLD 425 // gold; UnitBalance.slk goldcost of Hpal, Obla, Udea and Edem in 1.29.2
#define TOKEN_LUMBER 100 // lumber; their lumbercost
#define TOKEN_FOOD 5 // food; their fused

/* The map overrides that give the fixture a priced hero and an altar for it, and the player who buys. */
typedef struct {
    mapInfo_t mapinfo;
    mapInfo_t const *saved;
    unitData_t custom[2];
    unitModification_t hero_mods[4], altar_mods[2];
    edict_t *clent, *altar;
    gameClient_t *client;
} tokenFix_t;

static int32_t const token_gold = TOKEN_GOLD, token_lumber = TOKEN_LUMBER, token_food = TOKEN_FOOD, token_time = 10;
static float const token_life = 250.0f; /* the fixture's Farm has no hit points */

static void token_setup(tokenFix_t *f, uint32_t tokens) {
    memset(f, 0, sizeof(*f));
    f->hero_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&token_gold);
    f->hero_mods[1] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&token_lumber);
    f->hero_mods[2] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&token_food);
    f->hero_mods[3] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = (void *)&token_time);
    f->altar_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "H0tk");
    f->altar_mods[1] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&token_life);
    f->custom[0] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = TOKEN_HERO, .numbeOfModifications = 4, .modifications = f->hero_mods);
    f->custom[1] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = TOKEN_ALTAR, .numbeOfModifications = 2, .modifications = f->altar_mods);
    reset_entities(); setup_test_world();
    f->saved = level.mapinfo;
    f->mapinfo = MAKE(mapInfo_t, .num_userCreatedUnits = 2, .userCreatedUnits = f->custom);
    f->mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &f->mapinfo;
    G_SetMapUnitOverrides(&f->mapinfo);
    f->clent = &g_edicts[0];
    f->client = f->clent->client;
    f->client->ps.number = 0;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = tokens;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f->altar = alloc_test_unit(TOKEN_ALTAR, 256, 192);
    f->altar->s.player = 0;
}

static void token_done(tokenFix_t *f) {
    f->client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f->saved;
    reset_entities(); setup_test_world();
}

static uint32_t token_stat(tokenFix_t const *f, uint32_t state) { return f->client->ps.stats[state]; }

/* The first hero at an altar is paid for with the token: no gold, no lumber, its food. */
TEST(wc3_hero_token, altar_trains_a_hero_for_the_token) {
    tokenFix_t f;

    token_setup(&f, 1);
    T_EQ(G_UnitBalance(TOKEN_HERO)->goldCost, TOKEN_GOLD);
    T_EQ(G_GetTrainCommandState(f.client, f.altar, TOKEN_HERO, NULL, 0), BUILD_COMMAND_AVAILABLE);
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(G_ProductionQueueCount(f.altar), 1);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_FOOD_USED), TOKEN_FOOD);
    token_done(&f);
}

/* Without a token the hero has its price, and a token does not pay for a unit that is no hero. */
TEST(wc3_hero_token, second_hero_and_other_units_cost_their_price) {
    tokenFix_t f;
    UnitProfile_t profile;

    token_setup(&f, 1);
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(G_GetTrainCommandState(f.client, f.altar, TOKEN_HERO, NULL, 0), BUILD_COMMAND_UNAFFORDABLE);
    T_ASSERT(!SP_TrainUnit(f.altar, TOKEN_HERO));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = TOKEN_GOLD + 7;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = TOKEN_LUMBER - 1;
    T_ASSERT(!SP_TrainUnit(f.altar, TOKEN_HERO));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = TOKEN_LUMBER + 3;
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(G_ProductionQueueCount(f.altar), 2);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 7);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), 3);

    /* A Peasant (75 gold in the fixture) is not bought with a token. */
    profile = *f.altar->data.UnitProfile;
    profile.trains = "hpea";
    f.altar->data.UnitProfile = &profile;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    T_EQ(G_GetTrainCommandState(f.client, f.altar, MAKEFOURCC('h','p','e','a'), NULL, 0), BUILD_COMMAND_UNAFFORDABLE);
    T_ASSERT(!SP_TrainUnit(f.altar, MAKEFOURCC('h','p','e','a')));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 1);
    token_done(&f);
}

/* Cancelling gives back what was paid: the token for the free hero, gold and lumber for the bought one. */
TEST(wc3_hero_token, cancel_returns_the_token_or_the_resources) {
    tokenFix_t f;

    token_setup(&f, 1);
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = TOKEN_GOLD;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = TOKEN_LUMBER;
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);

    T_ASSERT(G_CancelTrainingQueueItem(f.altar, 1, true));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), TOKEN_GOLD);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), TOKEN_LUMBER);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);

    T_ASSERT(G_CancelTrainingQueueItem(f.altar, 0, true));
    T_EQ(G_ProductionQueueCount(f.altar), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), TOKEN_GOLD);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), TOKEN_LUMBER);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 1);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_FOOD_USED), 0);

    /* The returned token buys the next hero, and a cancel without refund (the altar died) returns nothing. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);
    T_ASSERT(G_CancelTrainingQueueItem(f.altar, 0, false));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);
    token_done(&f);
}

/* The command card shows what the code charges: no gold and no lumber beside the hero while a token pays. */
TEST(wc3_hero_token, tooltip_shows_no_price_while_a_token_pays) {
    tokenFix_t f;
    gameClient_t *old = ui_current_client;
    char text[512];

    token_setup(&f, 1);
    ui_current_client = f.client;
    UI_FormatTooltip("H0tk", "Summon Paladin", NULL, 0, text, sizeof(text));
    T_NULL(strstr(text, "425"));
    T_NULL(strstr(text, "100"));
    T_NOT_NULL(strstr(text, " 5 "));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    UI_FormatTooltip("H0tk", "Summon Paladin", NULL, 0, text, sizeof(text));
    T_NOT_NULL(strstr(text, "425"));
    T_NOT_NULL(strstr(text, "100"));
    ui_current_client = old;
    token_done(&f);
}

/* A Tavern hero is hired with the token as well; the next one has its price. */
TEST(wc3_hero_token, tavern_hires_a_hero_for_the_token) {
    static UnitAbilities_t const abilities = { .abilList = "Aneu,Asud", .heroAbilList = "" };
    UnitProfile_t profile = { .sellUnits = "H0tk" };
    tokenFix_t f;
    edict_t *tavern, *patron;
    gameCommandButton_t buttons[4];
    shopItemButtonsParams_t params;

    token_setup(&f, 1);
    /* A shop button needs the unit's art and place on the card, which the fixture's Paladin row does not carry. */
    T_ASSERT(G_TestPushAbilityConfig("[H0tk]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroPaladin.blp\nButtonpos=0,0\nTip=Paladin\n"));
    patron = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 100, 0);
    patron->s.player = 0;
    patron->health.value = patron->health.max_value = 100.0f;
    patron->movetype = MOVETYPE_STEP;
    patron->collision = 16.0f;
    patron->svflags |= SVF_MONSTER;
    gi.LinkEntity(patron);
    tavern = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    tavern->data.UnitProfile = &profile;
    tavern->data.UnitAbilities = &abilities;
    tavern->s.player = PLAYER_NEUTRAL_PASSIVE;
    tavern->collision = 32.0f;
    tavern->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    G_SetStockSlots(tavern, false, 11);
    gi.LinkEntity(tavern);
    T_ASSERT(G_AddUnitStock(tavern, TOKEN_HERO, 2, 2));
    params = MAKE(shopItemButtonsParams_t, .client = f.client, .shop = tavern, .buttons = buttons, .max_buttons = 4);

    T_EQ(G_GetShopButtons(&params), 1);
    T_ASSERT(!buttons[0].disabled);
    T_ASSERT(G_ShopPurchaseUnit(f.clent, tavern, TOKEN_HERO));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_FOOD_USED), TOKEN_FOOD);

    T_EQ(G_GetShopButtons(&params), 1);
    /* Once the token is spent, the unaffordable Hero stays clickable and purchase refuses with Nogold (1.29.2, #2812). */
    T_ASSERT(!buttons[0].disabled);
    T_ASSERT(!G_ShopPurchaseUnit(f.clent, tavern, TOKEN_HERO));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = TOKEN_GOLD;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = TOKEN_LUMBER;
    T_ASSERT(G_ShopPurchaseUnit(f.clent, tavern, TOKEN_HERO));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_LUMBER), 0);
    G_TestPopAbilityConfig();
    token_done(&f);
}

/* The melee script's SetPlayerState is what hands the token out; the natives read back what they stored. */
TEST(wc3_hero_token, jass_player_state_round_trips) {
    tokenFix_t f;

    token_setup(&f, 0);
    T_ASSERT(run_test_jass(
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_HERO_TOKENS) == 1, \"token is stored\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_HERO_TOKENS, 1)\n"
        "endfunction\n"));
    T_ASSERT(check_jass("Check"));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 1);
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 0);
    token_done(&f);
}

/* A save keeps the tokens a player holds and which queued hero a token paid for, so a cancel after loading still
 * returns the token and not gold. */
TEST(wc3_save, hero_tokens_and_the_token_paid_hero_round_trip) {
    cstring_t path = Test_TempPath("wc3-hero-token.bin");
    tokenFix_t f;

    token_setup(&f, 3);
    T_ASSERT(SP_TrainUnit(f.altar, TOKEN_HERO));
    T_ASSERT(G_UnitHasFlag(f.altar->build, UNIT_FLAG_TRAINING_TOKEN));
    T_ASSERT(WriteGame(path));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    G_SetUnitFlag(f.altar->build, UNIT_FLAG_TRAINING_TOKEN, false);
    T_ASSERT(ReadGame(path));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 2);
    T_NOT_NULL(f.altar->build);
    T_ASSERT(G_CancelTrainingQueueItem(f.altar, 0, true));
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_HERO_TOKENS), 3);
    T_EQ(token_stat(&f, PLAYERSTATE_RESOURCE_GOLD), 0);
    remove(path);
    token_done(&f);
}

#endif
