#ifdef BZ_TESTS

/* What GetUnitGoldCost and GetUnitWoodCost answer for a Hero. common.ai's StartUnit orders a unit only once the
 * player can pay those prices. The natives answered the UnitBalance price for a Hero too, so a melee computer saved
 * 425 gold and 100 lumber for the first Hero its hero token pays for, and trained nothing meanwhile (113 to 135 s in
 * three human.ai games on PlunderIsle). 1.29.2's undead.ai ordered its Crypt Lord one second after the Altar was done
 * with 210 gold and 50 lumber; a dead level-1 Hero it left unrevived until gold and lumber passed the training price
 * (docs/games/warcraft-3/player-ai-hero-cost.md). */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    HC_HERO = MAKEFOURCC('H','p','a','l'),
    HC_ALTAR = MAKEFOURCC('h','a','l','t'),
    HC_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    HC_OTHER = 1, // another player, whose token buys this one nothing
    HC_GOLD = 100, // gold; under the fixture Paladin's 400, as the 210 retail ordered with is under 425
    HC_LUMBER = 20, // lumber; under its 90
};

/* Not the stock prices (425 and 100, 135 and 0), so the answers cannot come from a constant. */
static const char hc_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K400\nC;X3;K90\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K130\nC;X3;K5\nC;X4;K420\nC;X5;K20\nC;X7;K2\nE\n";
static const char hc_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"hfoo\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* HumanUnitFunc.txt's shape: the Altar of Kings trains the Paladin and revives Heroes. */
static const char hc_profile_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Trains\"\nC;X3;K\"Revive\"\n"
    "C;X1;Y2;K\"Hpal\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K\"Hpal\"\nC;X3;K\"1\"\nE\n";

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    player_t *player;
} hcFix_t;

static hcFix_t hc_install(void) {
    hcFix_t f = { parse_slk_string(hc_balance_slk), parse_slk_string(hc_ui_slk), parse_slk_string(hc_profile_slk) };
    gameClient_t *client = &game.clients[HC_PLAYER];
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    client->ps.number = HC_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = HC_GOLD;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = HC_LUMBER;
    client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    game.clients[HC_OTHER].ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    f.player = &client->ps;
    return f;
}

static void hc_restore(hcFix_t f) {
    G_BotStop(HC_PLAYER);
    reset_entities();
    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    game.clients[HC_OTHER].ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    memset(game.clients[HC_PLAYER].tech, 0, sizeof(game.clients[HC_PLAYER].tech));
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *hc_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = HC_PLAYER;
    unit->svflags |= SVF_MONSTER;
    return unit;
}

/* Starts the script and runs its first pass; a script that hit MissingAIAction has a pending runtime error. */
static bool hc_script(hcFix_t const *f, cstring_t script) {
    if (!G_BotStart(f->player, script, BOT_MELEE)) return false;
    G_BotRunFrame();
    return level.bots[HC_PLAYER].vm && !jass_rterror_pending(level.bots[HC_PLAYER].vm);
}

/* human.ai's SetBuildUnit(1, hero_id) behind a finished Altar, with a token and less than the Hero's price: StartUnit
 * orders it, the token pays, and the gold and lumber stay for the rest of the build order. */
TEST(wc3_bot_hero_cost, token_holder_orders_its_hero_under_the_price) {
    hcFix_t f = hc_install();
    edict_t *altar = hc_unit(HC_ALTAR, 0);

    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    T_ASSERT(hc_script(&f, "test_hero_cost.ai"));
    T_NOT_NULL(altar->build);
    if (altar->build) T_EQ(altar->build->class_id, (uint32_t)HC_HERO);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS], 0);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], HC_GOLD);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_LUMBER], HC_LUMBER);
    hc_restore(f);
}

/* Without a token the same pass waits for the price, as before. */
TEST(wc3_bot_hero_cost, no_token_waits_for_the_price) {
    hcFix_t f = hc_install();
    edict_t *altar = hc_unit(HC_ALTAR, 0);

    T_ASSERT(hc_script(&f, "test_hero_cost.ai"));
    T_NULL(altar->build);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], HC_GOLD);
    hc_restore(f);
}

/* The token prices only Heroes, and only for the AI's own player. */
TEST(wc3_bot_hero_cost, token_prices_only_heroes_of_its_own_player) {
    hcFix_t f = hc_install();

    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    T_ASSERT(hc_script(&f, "test_hero_cost_token.ai"));
    G_BotStop(HC_PLAYER);
    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    game.clients[HC_OTHER].ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    T_ASSERT(hc_script(&f, "test_hero_cost_table.ai"));
    hc_restore(f);
}

/* A Hero the player owns dead is asked for at its training price, not its revival price (170 gold for a level-1
 * Paladin in 1.29.2): retail's computer waited for the training price before it revived. */
TEST(wc3_bot_hero_cost, dead_hero_costs_its_training_price) {
    hcFix_t f = hc_install();
    edict_t *hero = hc_unit(HC_HERO, 128);

    hero->health.value = hero->health.max_value = 650.0f;
    hero->unit_state->hero.level = 1;
    unit_die(hero, NULL);
    T_ASSERT(hc_script(&f, "test_hero_cost_table.ai"));
    hc_restore(f);
}

#endif
