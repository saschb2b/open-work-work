#ifdef BZ_TESTS

/* 1.29.2's Units\MiscGame.txt sets what a cancel gives back ("// refund rates": ConstructionRefundRate=0.75,
 * ResearchRefundRate=1.0, ReviveRefundRate=1.0, TrainRefundRate=1.0) and caps an Altar's revival ("// Max revival cost
 * of a hero": HeroMaxReviveCostGold=700, HeroMaxReviveCostLumber=0, HeroMaxReviveTime=150). The engine used constants
 * equal to the stock rates and read no cap, so a map's war3mapMisc.txt that changes them played as stock. */

#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    RR_HERO = MAKEFOURCC('H','p','a','l'),
    RR_BIG = MAKEFOURCC('H','b','i','g'), // a map's expensive, slow hero that the caps reach
    RR_ALTAR = MAKEFOURCC('h','a','l','t'),
    RR_START = 5000, // gold and lumber the player starts each test with
    RR_PAID_GOLD = 100, // gold; what each cancelled construction, unit and research had charged
    RR_PAID_LUMBER = 50, // lumber; the same
    RR_REVIVE_GOLD = 340, // gold; a level 5 Paladin at the Altar: 425 * (0.4 + 0.1 * 4)
};

/* Hpal is the retail Paladin (425 gold, 100 lumber, 55 seconds); Hbig is no retail hero. */
static const char rr_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\nC;X5;K\"bldtm\"\n"
    "C;X6;K\"isbldg\"\nC;X7;K\"STR\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K22\n"
    "C;X1;Y3;K\"Hbig\"\nC;X2;K900\nC;X3;K200\nC;X4;K650\nC;X5;K100\nC;X7;K22\n"
    "C;X1;Y4;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\nE\n";
static const char rr_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"Hbig\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char rr_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Revive\"\n"
    "C;X1;Y2;K\"halt\"\nC;X2;K\"1\"\nE\n";

/* MiscGame.txt's revival factors, which every fixture below shares. */
#define RR_REVIVE_FACTORS \
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n" \
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
/* None of the stock rates, so each refund proves its own key was read. */
static const char rr_misc_rates[] =
    "[Misc]\n" RR_REVIVE_FACTORS
    "ConstructionRefundRate=0.5\nResearchRefundRate=0.25\nReviveRefundRate=0.5\nTrainRefundRate=0.3\n";
/* 1.29.2's rates and caps as MiscGame.txt writes them. */
static const char rr_misc_stock[] =
    "[Misc]\n" RR_REVIVE_FACTORS
    "ConstructionRefundRate=0.75\nResearchRefundRate=1.0\nReviveRefundRate=1.0\nTrainRefundRate=1.0\n"
    "HeroMaxReviveCostGold=700\nHeroMaxReviveCostLumber=0\nHeroMaxReviveTime=150\n";
/* Data that leaves every rate and cap out, as the test world and a total conversion's own MiscGame.txt may. */
static const char rr_misc_bare[] = "[Misc]\n" RR_REVIVE_FACTORS;

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    stbIniCache_t old_misc;
    gameClient_t *client;
} rrFix_t;

static rrFix_t rr_install(cstring_t misc) {
    rrFix_t f = { parse_slk_string(rr_balance_slk), parse_slk_string(rr_ui_slk), parse_slk_string(rr_profile_slk),
                  .client = &game.clients[0] };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    memset(f.client->tech, 0, sizeof(f.client->tech));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = RR_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = RR_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    return f;
}

static void rr_restore(rrFix_t f) {
    reset_entities();
    memset(f.client->tech, 0, sizeof(f.client->tech));
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *rr_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit->health.value = unit->health.max_value = 500.0f;
    return unit;
}

static int32_t rr_gold(rrFix_t const *f) { return (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static int32_t rr_lumber(rrFix_t const *f) { return (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER]; }

/* A paid building under construction, cancelled by its owner; returns the gold and lumber given back. */
static void rr_cancel_construction(rrFix_t *f, int32_t *gold, int32_t *lumber) {
    edict_t *building = rr_unit(MAKEFOURCC('h','b','a','r'), 0);
    construction_t *site;
    building->s.flags |= EF_BUILDING;
    site = G_AddConstruction(building);
    site->paid = true;
    site->payer = 0;
    site->gold = RR_PAID_GOLD;
    site->lumber = RR_PAID_LUMBER;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_CancelStructureConstruction(building));
    *gold = rr_gold(f), *lumber = rr_lumber(f);
}

/* A unit at the head of a Barracks' queue, cancelled by its owner. */
static void rr_cancel_training(rrFix_t *f, int32_t *gold, int32_t *lumber) {
    static UnitBalance_t const balance = { .goldCost = RR_PAID_GOLD, .lumberCost = RR_PAID_LUMBER };
    edict_t *producer = rr_unit(MAKEFOURCC('h','b','a','r'), 0), *queued = rr_unit(MAKEFOURCC('h','f','o','o'), 0);
    producer->build = queued;
    G_SetUnitFlag(queued, UNIT_FLAG_TRAINING, true);
    queued->data.UnitBalance = &balance;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_CancelTrainingQueueItem(producer, 0, true));
    *gold = rr_gold(f), *lumber = rr_lumber(f);
}

/* A research at the head of a Blacksmith's queue, cancelled by its owner. */
static void rr_cancel_research(rrFix_t *f, int32_t *gold, int32_t *lumber) {
    uint32_t const upgrade = MAKEFOURCC('R','h','m','e');
    edict_t *producer = rr_unit(MAKEFOURCC('h','b','l','a'), 0), *queued = rr_unit(MAKEFOURCC('h','b','l','a'), 0);
    research_t *study = G_AddResearch(queued);
    study->upgrade = upgrade;
    study->level = 1;
    study->gold = RR_PAID_GOLD;
    study->lumber = RR_PAID_LUMBER;
    producer->build = queued;
    G_SetUnitFlag(queued, UNIT_FLAG_TRAINING, true);
    G_AddPlayerTechInProgress(f->client, upgrade, 1);
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_CancelTrainingQueueItem(producer, 0, true));
    *gold = rr_gold(f), *lumber = rr_lumber(f);
}

/* A hero of the player's that died and dissipated, through the game's own death and decay. */
static edict_t *rr_dead_hero(uint32_t class_id, uint32_t level) {
    edict_t *hero = rr_unit(class_id, 2000);
    hero->health.value = hero->health.max_value = 650.0f;
    hero->unit_state->hero.level = level;
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(hero);
    return hero;
}

/* A level 5 Paladin's revival at the Altar (340 gold), cancelled; returns the gold given back. */
static int32_t rr_cancel_revival(rrFix_t *f) {
    edict_t *altar = rr_unit(RR_ALTAR, 0), *hero = rr_dead_hero(RR_HERO, 5);
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = RR_REVIVE_GOLD;
    T_ASSERT(G_QueueHeroRevive(altar, hero));
    T_EQ(rr_gold(f), 0);
    T_ASSERT(G_CancelHeroRevive(altar, hero));
    return rr_gold(f);
}

/* A map's rates: half of the construction (100 and 50 become 50 and 25), 0.3 of the unit (30 and 15), a quarter of the
 * research (25, and 12.5 rounds down to 12) and half of the revival (170). */
TEST(wc3_refund_rates, map_rates_set_each_cancel_refund) {
    rrFix_t f = rr_install(rr_misc_rates);
    int32_t gold, lumber;

    rr_cancel_construction(&f, &gold, &lumber);
    T_EQ(gold, 50);
    T_EQ(lumber, 25);
    rr_cancel_training(&f, &gold, &lumber);
    T_EQ(gold, 30);
    T_EQ(lumber, 15);
    rr_cancel_research(&f, &gold, &lumber);
    T_EQ(gold, 25);
    T_EQ(lumber, 12);
    T_EQ(rr_cancel_revival(&f), RR_REVIVE_GOLD / 2);
    rr_restore(f);
}

/* The stock rates, written out or left out: three quarters of a construction, all of a unit, a research and a
 * revival, as the engine refunded before it read them. */
TEST(wc3_refund_rates, stock_rates_refund_as_before) {
    cstring_t const data[] = { rr_misc_stock, rr_misc_bare };
    FOR_LOOP(i, 2) {
        rrFix_t f = rr_install(data[i]);
        int32_t gold, lumber;

        rr_cancel_construction(&f, &gold, &lumber);
        T_EQ(gold, 75);
        T_EQ(lumber, 37);
        rr_cancel_training(&f, &gold, &lumber);
        T_EQ(gold, RR_PAID_GOLD);
        T_EQ(lumber, RR_PAID_LUMBER);
        rr_cancel_research(&f, &gold, &lumber);
        T_EQ(gold, RR_PAID_GOLD);
        T_EQ(lumber, RR_PAID_LUMBER);
        T_EQ(rr_cancel_revival(&f), RR_REVIVE_GOLD);
        rr_restore(f);
    }
}

/* Hbig at level 10 by the factors: 900 * (0.4 + 0.1 * 9) = 1170 gold (under 900 * ReviveMaxFactor) and
 * 100 * 10 * 0.65 = 650 seconds held at 100 * ReviveMaxTimeFactor = 200. The stock caps hold them at 700 gold and 150
 * seconds; a Paladin of level 5 (340 gold, 178.75 held at 110 seconds) is under both and unchanged. */
TEST(wc3_refund_rates, stock_caps_hold_revive_cost_and_time) {
    cstring_t const data[] = { rr_misc_stock, rr_misc_bare };
    FOR_LOOP(i, 2) {
        rrFix_t f = rr_install(data[i]);
        edict_t *altar = rr_unit(RR_ALTAR, 0), *big = rr_dead_hero(RR_BIG, 10), *paladin = rr_dead_hero(RR_HERO, 5);

        T_EQ(G_HeroReviveGoldCost(big), 700);
        T_EQ(G_HeroReviveLumberCost(big), 0);
        T_FEQ(G_HeroReviveTime(big), 150.0f, 0.01f);
        T_EQ(G_HeroReviveGoldCost(paladin), RR_REVIVE_GOLD);
        T_FEQ(G_HeroReviveTime(paladin), 110.0f, 0.01f);
        T_ASSERT(G_QueueHeroRevive(altar, big));
        T_EQ(rr_gold(&f), RR_START - 700);
        T_EQ(rr_lumber(&f), RR_START);
        rr_restore(f);
    }
}

/* A map's caps, and a lumber price by the factors (200 * 0.5 = 100) that the lumber cap holds at 60. */
TEST(wc3_refund_rates, map_caps_hold_revive_cost_and_time) {
    rrFix_t f = rr_install(
        "[Misc]\nReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0.5\nReviveLumberLevelFactor=0\n"
        "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
        "HeroMaxReviveCostGold=1000\nHeroMaxReviveCostLumber=60\nHeroMaxReviveTime=180\n");
    edict_t *altar = rr_unit(RR_ALTAR, 0), *big = rr_dead_hero(RR_BIG, 10);

    T_EQ(G_HeroReviveGoldCost(big), 1000);
    T_EQ(G_HeroReviveLumberCost(big), 60);
    T_FEQ(G_HeroReviveTime(big), 180.0f, 0.01f);
    T_ASSERT(G_QueueHeroRevive(altar, big));
    T_EQ(rr_gold(&f), RR_START - 1000);
    T_EQ(rr_lumber(&f), RR_START - 60);
    rr_restore(f);
}

/* A map script's revive order at an Altar still under construction: 1.29.2 refuses it, the finished Altar takes it. */
TEST(wc3_building, scripted_revival_waits_for_construction) {
    rrFix_t f = rr_install(rr_misc_stock);
    edict_t *altar = rr_unit(RR_ALTAR, 0), *hero = rr_dead_hero(RR_HERO, 5);

    G_AddConstruction(altar);
    T_ASSERT(!G_QueueHeroRevive(altar, hero));
    T_EQ(G_ProductionQueueCount(altar), 0);
    T_EQ(rr_gold(&f), RR_START);
    G_FreeConstruction(altar);
    T_ASSERT(G_QueueHeroRevive(altar, hero));
    rr_restore(f);
}

#endif
