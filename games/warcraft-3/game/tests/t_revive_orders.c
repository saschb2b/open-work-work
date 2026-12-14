#ifdef BZ_TESTS
/*
 * t_revive_orders.c — the order forms of an Altar's revival and a Tavern's awakening, which map scripts and AI
 * scripts use, as 1.29.2 answers them (tools/parity/probes/revive-food.j, issue #692):
 * IssueTargetOrderById(altar, 852039, hero) ("revive") queues the revival, and
 * IssueNeutralTargetOrderById(player, tavern, 852466, hero) ("awaken") brings the Hero back at once; both are refused
 * without food for the Hero, and the immediate forms are refused. Both orders used to return false.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

enum {
    RO_HERO = MAKEFOURCC('H','p','a','l'),
    RO_ALTAR = MAKEFOURCC('h','a','l','t'),
    RO_TAVERN = MAKEFOURCC('n','t','a','v'),
    RO_START = 5000, // gold and lumber the player starts each test with
    RO_CAP = 12, // food; a Town Hall's, the probe's cap
};

/* The Paladin's price and food (425 gold, 100 lumber, 5 food) and the Altar, as 1.29.2's UnitBalance has them. */
static const char ro_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\nC;X5;K\"bldtm\"\n"
    "C;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\nE\n";
/* The Altar revives (HumanUnitStrings.txt's Revive=1). */
static const char ro_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"id\"\nC;X2;K\"Revive\"\nC;X1;Y2;K\"halt\"\nC;X2;K\"1\"\nE\n";
/* Ane2 (a 450 customer radius, any unit) and Aawa as AbilityData.slk has them. */
static const char ro_ability_slk[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;Y2;X2;K\"Aneu\"\nC;Y2;X3;K450\nC;Y2;X4;K16\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"Aawa\"\nC;Y3;X2;K\"Aawa\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nE\n";
/* MiscGame.txt's revive and awaken keys in 1.29.2. */
static const char ro_misc[] =
    "[Misc]\nHeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroReviveManaStart=1\nHeroReviveManaFactor=0.0\nHeroReviveLifeFactor=1.0\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";
/* The probe's orders, given the Altar, the Tavern and the dead Paladin. */
static const char ro_jass[] =
    "function refused takes unit altar, unit tavern, unit hero returns nothing\n"
    "  call BJassAssert(not IssueTargetOrderById(altar, 852039, hero), \"revive without food\")\n"
    "  call BJassAssert(not IssueNeutralTargetOrderById(Player(0), tavern, 852466, hero), \"awaken without food\")\n"
    "endfunction\n"
    "function revive takes unit altar, unit tavern, unit hero returns nothing\n"
    "  call BJassAssert(not IssueImmediateOrderById(altar, 'Hpal'), \"the Hero's type is no revive order\")\n"
    "  call BJassAssert(not IssueImmediateOrderById(altar, 852039), \"revive wants a target\")\n"
    "  call BJassAssert(IssueTargetOrderById(altar, 852039, hero), \"the Altar revives\")\n"
    "endfunction\n"
    "function awaken takes unit altar, unit tavern, unit hero returns nothing\n"
    "  call BJassAssert(not IssueNeutralImmediateOrderById(Player(0), tavern, 852466), \"awaken wants a target\")\n"
    "  call BJassAssert(IssueNeutralTargetOrderById(Player(0), tavern, 852466, hero), \"the Tavern awakens\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

static UnitAbilities_t const ro_tavern_abilities = { .abilList = "Ane2,Avul,Aawa" };
static UnitProfile_t ro_tavern_profile = { .sellUnits = "Nalc" }; /* a Tavern sells Heroes: it is a unit shop */

/* The swapped-in tables of one test, what they replaced, and player 0 with its Altar, the Tavern and a dead
 * Paladin. */
typedef struct {
    slkTestData_t *balance, *profile, *ability, *old_balance, *old_profile, *old_ability;
    stbIniCache_t old_misc;
    edict_t *altar, *tavern, *hero;
    gameClient_t *client;
} roFix_t;

static edict_t *ro_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 100.0f;
    gi.LinkEntity(unit);
    return unit;
}

/* Food at `used` of 12; the Paladin died far away and dissipated, through the game's own death and decay, so it
 * awaits revival; a Peasant stands at the Tavern as its customer. */
static roFix_t ro_install(int32_t used) {
    roFix_t f = { parse_slk_string(ro_balance_slk), parse_slk_string(ro_profile_slk), parse_slk_string(ro_ability_slk) };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_ability = G_SetSLKRows("AbilityData", f.ability);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, ro_misc);
    g_edicts[0].client = f.client = &game.clients[0];
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = RO_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = RO_CAP;
    f.altar = ro_unit(RO_ALTAR, 600, 0);
    f.tavern = alloc_test_unit(RO_TAVERN, 0, 0);
    f.tavern->data.UnitAbilities = &ro_tavern_abilities;
    f.tavern->data.UnitProfile = &ro_tavern_profile;
    f.tavern->s.player = PLAYER_NEUTRAL_PASSIVE;
    f.tavern->collision = 32.0f;
    gi.LinkEntity(f.tavern);
    ro_unit(MAKEFOURCC('h','p','e','a'), 100, 0)->movetype = MOVETYPE_STEP;
    f.hero = ro_unit(RO_HERO, 2000, 0);
    f.hero->health.value = f.hero->health.max_value = 650.0f;
    f.hero->unit_state->hero.level = 1;
    unit_die(f.hero, NULL);
    unit_begin_decay(f.hero);
    f.hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(f.hero);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = used; /* whatever the death gave back */
    return f;
}

static void ro_restore(roFix_t f) {
    reset_entities();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetSLKRows("AbilityData", f.old_ability);
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.ability), free_slk_rows(f.profile), free_slk_rows(f.balance);
}

/* Calls the script's `name` with the Altar, the Tavern and the Hero; true when none of its assertions failed. */
static bool ro_call(roFix_t const *f, cstring_t name) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, name));
    jass_pushlighthandle(level.vm, f->altar, "unit");
    jass_pushlighthandle(level.vm, f->tavern, "unit");
    jass_pushlighthandle(level.vm, f->hero, "unit");
    jass_call(level.vm, 3);
    return !jass_rterror_pending(level.vm);
}

static int32_t ro_stat(roFix_t const *f, uint32_t stat) { return (int32_t)f->client->ps.stats[stat]; }

/* At 12 of 12 both orders are refused and charge nothing. At 6 of 12 the Altar's order queues the revival for 170
 * gold (425 * 0.4) and the Hero's 5 food, as its button does. */
TEST(wc3_revive_orders, an_altar_revives_a_hero_by_order) {
    roFix_t f = ro_install(RO_CAP);
    T_ASSERT(run_test_jass(ro_jass));
    T_ASSERT(ro_call(&f, "refused"));
    T_EQ(ro_stat(&f, PLAYERSTATE_RESOURCE_GOLD), RO_START);
    T_ASSERT(!G_HeroIsReviving(f.hero));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 6;
    T_ASSERT(ro_call(&f, "revive"));
    T_ASSERT(G_HeroIsReviving(f.hero));
    T_EQ(ro_stat(&f, PLAYERSTATE_RESOURCE_GOLD), RO_START - 170);
    T_EQ(ro_stat(&f, PLAYERSTATE_RESOURCE_FOOD_USED), 11);
    ro_restore(f);
}

/* The neutral order buys the awakening for the player, through their Peasant at the Tavern: the Paladin stands at
 * once with its 5 food (11 of 12). */
TEST(wc3_revive_orders, a_tavern_awakens_a_hero_by_neutral_order) {
    roFix_t f = ro_install(6);
    T_ASSERT(run_test_jass(ro_jass));
    T_ASSERT(ro_call(&f, "awaken"));
    T_ASSERT(!M_IsDead(f.hero));
    T_ASSERT(ro_stat(&f, PLAYERSTATE_RESOURCE_GOLD) < RO_START);
    T_EQ(ro_stat(&f, PLAYERSTATE_RESOURCE_FOOD_USED), 11);
    ro_restore(f);
}
#endif
