#ifdef BZ_TESTS

/* 1.29.2's AI scripts have no revive native. common.ai's build loop asks SetProduce for a hero the player owns dead
 * (n03_purple.ai: "revive Tichondrius as first priority", a hero no altar trains). The engine only tried to train:
 * the type limit refused it in a melee game, and without the limit a second, level 1 copy was trained. */

#include "../g_local.h"
#include "../ai/bot_trainer.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    REV_HERO = MAKEFOURCC('H','p','a','l'),
    REV_ALTAR = MAKEFOURCC('h','a','l','t'),
    REV_CAMP = MAKEFOURCC('h','b','a','r'), // trains the hero and revives nobody
    REV_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    REV_GOLD = 400, // gold; the fixture hero's price, not the stock 425
    REV_LUMBER = 90, // lumber; its price, not the stock 100
    REV_LEVEL = 3, // hero level; makes the revival price differ from the base factor
    REV_GOLD_COST = 280, // gold; 400 * (0.5 + 0.1 * (3 - 1))
    REV_LUMBER_COST = 25, // lumber; 90 * (0.1 + 0.1 * (3 - 1)) rounds down from 27 to 25 at the Altar
};

static const char rev_balance_slk[] =
    "ID;PWXL;N;E\nB;X10;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\nC;X9;K\"AGI\"\nC;X10;K\"INT\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K400\nC;X3;K90\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\nC;X9;K13\nC;X10;K17\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y4;K\"hbar\"\nC;X2;K160\nC;X3;K60\nC;X4;K1500\nC;X5;K60\nC;X6;K1\nE\n";
static const char rev_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"hbar\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* HumanUnitFunc.txt's shape: the Altar of Kings trains the heroes and has Revive=1. */
static const char rev_profile_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Trains\"\nC;X3;K\"Revive\"\n"
    "C;X1;Y2;K\"Hpal\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K\"Hpal\"\nC;X3;K\"1\"\n"
    "C;X1;Y4;K\"hbar\"\nC;X2;K\"Hpal\"\nE\n";
/* Not the stock factors (0.4 and 0.1 for gold, 0 for lumber), so the charge proves the revival path paid. The
 * lumber cap is raised with them: the stock HeroMaxReviveCostLumber=0 would hold the lumber charge at none. */
static const char rev_misc[] =
    "[Misc]\nReviveBaseFactor=0.5\nReviveLevelFactor=0.1\nReviveBaseLumberFactor=0.1\nReviveLumberLevelFactor=0.1\n"
    "ReviveMaxFactor=4\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2\nHeroMaxReviveCostLumber=350\n";

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    stbIniCache_t old_misc;
    player_t *player;
} revFix_t;

static revFix_t rev_install(void) {
    revFix_t f = { parse_slk_string(rev_balance_slk), parse_slk_string(rev_ui_slk), parse_slk_string(rev_profile_slk) };
    gameClient_t *client = &game.clients[REV_PLAYER];
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, rev_misc);
    client->ps.number = REV_PLAYER;
    client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    return f;
}

static void rev_restore(revFix_t f) {
    G_BotStop(REV_PLAYER);
    reset_entities();
    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    memset(game.clients[REV_PLAYER].tech, 0, sizeof(game.clients[REV_PLAYER].tech));
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *rev_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = REV_PLAYER;
    unit->svflags |= SVF_MONSTER;
    return unit;
}

/* A hero of the bot's that died and dissipated, through the game's own death and decay. */
static edict_t *rev_dead_hero(float x) {
    edict_t *hero = rev_unit(REV_HERO, x);
    hero->health.value = hero->health.max_value = 650.0f;
    hero->unit_state->hero.level = REV_LEVEL;
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(hero);
    return hero;
}

static int32_t rev_count(uint32_t class_id) {
    int32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) count++;
    return count;
}

/* Starts the script and runs its first pass; a script that hit MissingAIAction has a pending runtime error. */
static bool rev_script(revFix_t const *f, cstring_t script, botMode_t mode) {
    if (!G_BotStart(f->player, script, mode)) return false;
    G_BotRunFrame();
    return level.bots[REV_PLAYER].vm && !jass_rterror_pending(level.bots[REV_PLAYER].vm);
}

/* human.ai's SetBuildUnit(1, hero_id) after the hero died: the altar revives that hero, once, for the revival price. */
TEST(wc3_bot_hero_revive, set_produce_revives_the_dead_hero_at_the_altar) {
    revFix_t f = rev_install();
    edict_t *altar = rev_unit(REV_ALTAR, 0), *hero = rev_dead_hero(128);

    G_SetPlayerTechMaxAllowed(&game.clients[REV_PLAYER], REV_HERO, 1); /* Blizzard.j's bj_MELEE_HERO_TYPE_LIMIT */
    T_ASSERT(G_HeroAwaitsRevival(hero));
    T_ASSERT(rev_script(&f, "test_hero_revive.ai", BOT_MELEE));
    T_ASSERT(G_HeroIsReviving(hero));
    T_ASSERT(altar->build == hero);
    T_EQ(G_ProductionQueueCount(altar), 1);
    T_EQ(rev_count(REV_HERO), 1);
    T_EQ(hero->unit_state->hero.level, REV_LEVEL);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 1000 - REV_GOLD_COST);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_LUMBER], 1000 - REV_LUMBER_COST);
    rev_restore(f);
}

/* Without an altar the request waits: nothing is queued, and a building that trains the hero makes no second one,
 * with the melee type limit or, as in a campaign, without it. */
TEST(wc3_bot_hero_revive, no_altar_queues_nothing_and_trains_no_second_hero) {
    revFix_t f = rev_install();
    edict_t *camp = rev_unit(REV_CAMP, 0), *hero = rev_dead_hero(128);

    T_ASSERT(rev_script(&f, "test_hero_revive_idle.ai", BOT_MELEE));
    T_EQ(G_GetTrainCommandState(&game.clients[REV_PLAYER], camp, REV_HERO, NULL, 0), BUILD_COMMAND_AVAILABLE);
    T_ASSERT(!G_BotProduce(f.player, 1, REV_HERO, -1));
    G_SetPlayerTechMaxAllowed(&game.clients[REV_PLAYER], REV_HERO, 1);
    T_ASSERT(!G_BotProduce(f.player, 1, REV_HERO, -1));
    T_NULL(camp->build);
    T_ASSERT(!G_HeroIsReviving(hero));
    T_EQ(rev_count(REV_HERO), 1);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 1000);
    rev_restore(f);
}

/* The revival is the player's own command: it needs the revival price, and a hero token pays for no revival. A hero
 * whose corpse has not dissipated yet cannot be revived, and no copy is trained meanwhile. */
TEST(wc3_bot_hero_revive, needs_the_revival_price_and_a_dissipated_hero) {
    revFix_t f = rev_install();
    edict_t *altar = rev_unit(REV_ALTAR, 0), *hero = rev_dead_hero(128), *fresh;

    T_ASSERT(rev_script(&f, "test_hero_revive_idle.ai", BOT_MELEE));
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = REV_GOLD_COST - 1;
    f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    T_ASSERT(!G_BotProduce(f.player, 1, REV_HERO, -1));
    T_NULL(altar->build);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS], 1);
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = REV_GOLD_COST;
    T_ASSERT(G_BotProduce(f.player, 1, REV_HERO, -1));
    T_ASSERT(G_HeroIsReviving(hero));
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 0);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS], 1);

    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    fresh = rev_unit(REV_HERO, 256);
    fresh->health.value = fresh->health.max_value = 650.0f;
    unit_die(fresh, NULL);
    T_ASSERT(!G_HeroAwaitsRevival(fresh));
    T_ASSERT(!G_BotProduce(f.player, 1, REV_HERO, -1));
    T_EQ(G_ProductionQueueCount(altar), 1);
    T_EQ(rev_count(REV_HERO), 2);
    rev_restore(f);
}

/* Two dead heroes of one type (a campaign has no type limit) are two revivals; a third request has nobody left. */
TEST(wc3_bot_hero_revive, revives_as_many_dead_heroes_as_asked) {
    revFix_t f = rev_install();
    edict_t *altar = rev_unit(REV_ALTAR, 0), *first = rev_dead_hero(128), *second = rev_dead_hero(256);

    T_ASSERT(rev_script(&f, "test_hero_revive_idle.ai", BOT_CAMPAIGN));
    T_ASSERT(G_BotProduce(f.player, 2, REV_HERO, -1));
    T_ASSERT(G_HeroIsReviving(first) && G_HeroIsReviving(second));
    T_EQ(G_ProductionQueueCount(altar), 2);
    T_ASSERT(!G_BotProduce(f.player, 1, REV_HERO, -1));
    T_EQ(G_ProductionQueueCount(altar), 2);
    T_EQ(rev_count(REV_HERO), 2);
    rev_restore(f);
}

/* CampaignAI's SetNewHeroes(false) keeps no Hero from training: 1.29.2's SetProduce trained a Paladin the player never
 * had after it, in a melee and in a campaign AI (tools/parity/probes/produce-answers.j, #2905). Ours refused him. */
TEST(wc3_bot_hero_revive, new_heroes_off_trains_a_new_hero_all_the_same) {
    revFix_t f = rev_install();
    edict_t *altar = rev_unit(REV_ALTAR, 0), *hero;

    T_ASSERT(rev_script(&f, "test_hero_revive_campaign.ai", BOT_CAMPAIGN));
    T_ASSERT(!(level.bots[REV_PLAYER].flags & BOT_NEW_HEROES));
    T_NOT_NULL(altar->build);
    if (altar->build) T_ASSERT(G_UnitHasFlag(altar->build, UNIT_FLAG_TRAINING) && altar->build->class_id == REV_HERO);
    G_FreeEdict(altar);
    altar = rev_unit(REV_ALTAR, 512);
    hero = rev_dead_hero(128);
    T_ASSERT(G_BotProduce(f.player, 1, REV_HERO, -1)); /* a dead one is revived, as with new heroes on */
    T_ASSERT(altar->build == hero);
    rev_restore(f);
}

/* A dead Hero keeps the request waiting with no Altar at all, while his body dissolves and while the price is missing;
 * once an Altar revives him nothing waits. */
TEST(wc3_bot_hero_revive, a_dead_hero_waits_until_he_is_being_revived) {
    revFix_t f = rev_install();
    edict_t *fresh = rev_unit(REV_HERO, 256);

    T_ASSERT(rev_script(&f, "test_hero_revive_idle.ai", BOT_MELEE));
    T_ASSERT(!G_BotRequestWaits(f.player, REV_HERO, -1));
    unit_die(fresh, NULL);
    T_ASSERT(!G_HeroAwaitsRevival(fresh));
    T_ASSERT(G_BotRequestWaits(f.player, REV_HERO, -1));
    G_FreeEdict(fresh);
    rev_dead_hero(128);
    T_ASSERT(G_BotRequestWaits(f.player, REV_HERO, -1));
    rev_unit(REV_ALTAR, 0);
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = REV_GOLD_COST - 1;
    T_EQ(G_BotProduce(f.player, 1, REV_HERO, -1), 0);
    T_ASSERT(G_BotRequestWaits(f.player, REV_HERO, -1));
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = REV_GOLD_COST;
    T_EQ(G_BotProduce(f.player, 1, REV_HERO, -1), 1);
    T_ASSERT(!G_BotRequestWaits(f.player, REV_HERO, -1));
    rev_restore(f);
}

#endif
