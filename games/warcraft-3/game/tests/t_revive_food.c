#ifdef BZ_TESTS
/*
 * t_revive_food.c — bringing a dead Hero back needs free food, as 1.29.2 measures it
 * (tools/parity/probes/revive-food.j, docs/games/warcraft-3/hero-revival.md).
 *
 * With a Paladin dead and food at 12 of 12, the Altar's revive and the Tavern's awakening are refused and charge
 * nothing. With food free each is accepted and takes the Hero's 5 food at once: an Altar's queued revival holds it
 * until the Hero stands or the revival is cancelled. A Hero set to use no food is refused at the cap all the same.
 * ReviveHero, a trigger action, brings a Hero back over the cap.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    RF_HERO = MAKEFOURCC('H','p','a','l'),
    RF_ALTAR = MAKEFOURCC('h','a','l','t'),
    RF_TAVERN = MAKEFOURCC('n','t','a','v'),
    RF_START = 5000, // gold and lumber the player starts each test with
    RF_CAP = 12, // food; a Town Hall's, the probe's cap
};

/* The Paladin's price and food (425 gold, 100 lumber, 5 food) and the Altar, as 1.29.2's UnitBalance has them. */
static const char rf_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\nC;X5;K\"bldtm\"\n"
    "C;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\nE\n";
static const char rf_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char rf_config[] = "[Hpal]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroPaladin.blp\n";
/* HumanUnitStrings.txt's shape: the Paladin's Revivetip and Awakentip, and the Altar revives (Revive=1). */
static const char rf_profile_slk[] =
    "ID;PWXL;N;E\nB;X4;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Revivetip\"\nC;X3;K\"Awakentip\"\nC;X4;K\"Revive\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"Revive at the altar\"\nC;X3;K\"Wake the Paladin\"\n"
    "C;X1;Y3;K\"halt\"\nC;X4;K\"1\"\nE\n";
/* Ane2 (a 450 customer radius, any unit) and Aawa as AbilityData.slk has them. */
static const char rf_ability_slk[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;Y2;X2;K\"Aneu\"\nC;Y2;X3;K450\nC;Y2;X4;K16\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"Aawa\"\nC;Y3;X2;K\"Aawa\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nE\n";
/* MiscGame.txt's revive and awaken keys in 1.29.2. */
static const char rf_misc[] =
    "[Misc]\nHeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroReviveManaStart=1\nHeroReviveManaFactor=0.0\nHeroReviveLifeFactor=1.0\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";

static UnitAbilities_t const rf_tavern_abilities = { .abilList = "Ane2,Avul,Aawa" };
static UnitProfile_t rf_tavern_profile = { .sellUnits = "Nalc" }; /* a Tavern sells Heroes: it is a unit shop */

/* The swapped-in tables of one test, what they replaced, and player 0 with its Altar, the Tavern and a dead
 * Paladin. */
typedef struct {
    slkTestData_t *balance, *profile, *ability, *ui, *old_balance, *old_profile, *old_ability, *old_ui;
    stbIniCache_t old_misc;
    edict_t *clent, *altar, *tavern, *hero;
    gameClient_t *client;
} rfFix_t;

static edict_t *rf_unit(uint32_t class_id, float x, uint32_t player) {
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
static rfFix_t rf_install(int32_t used) {
    rfFix_t f = { parse_slk_string(rf_balance_slk), parse_slk_string(rf_profile_slk), parse_slk_string(rf_ability_slk),
                  parse_slk_string(rf_ui_slk) };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    G_TestPushAbilityConfig(rf_config);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_ability = G_SetSLKRows("AbilityData", f.ability);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, rf_misc);
    f.clent = &g_edicts[0];
    f.client = f.clent->client = &game.clients[0];
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = RF_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = RF_CAP;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = used;
    f.altar = rf_unit(RF_ALTAR, 600, 0);
    f.tavern = alloc_test_unit(RF_TAVERN, 0, 0);
    f.tavern->data.UnitAbilities = &rf_tavern_abilities;
    f.tavern->data.UnitProfile = &rf_tavern_profile;
    f.tavern->s.player = PLAYER_NEUTRAL_PASSIVE;
    f.tavern->collision = 32.0f;
    gi.LinkEntity(f.tavern);
    rf_unit(MAKEFOURCC('h','p','e','a'), 100, 0)->movetype = MOVETYPE_STEP;
    G_SelectEntity(f.client, f.tavern);
    f.hero = rf_unit(RF_HERO, 2000, 0);
    f.hero->health.value = f.hero->health.max_value = 650.0f;
    f.hero->unit_state->hero.level = 1;
    unit_die(f.hero, NULL);
    unit_begin_decay(f.hero);
    f.hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(f.hero);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = used; /* whatever the death gave back */
    return f;
}

static void rf_restore(rfFix_t f) {
    reset_entities();
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetSLKRows("AbilityData", f.old_ability);
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.ability), free_slk_rows(f.profile), free_slk_rows(f.ui), free_slk_rows(f.balance);
}

static int32_t rf_food(rfFix_t const *f) { return (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED]; }
static int32_t rf_gold(rfFix_t const *f) { return (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }

/* At 12 of 12 the Altar refuses and charges nothing. At 6 of 12 it queues the revival for 170 gold (425 * 0.4) and
 * takes the 5 food at once (11 of 12); a cancel gives both back, and the Hero standing up does not take its food a
 * second time. */
TEST(wc3_revive_food, an_altar_needs_food_and_holds_it_while_reviving) {
    rfFix_t f = rf_install(RF_CAP);
    T_ASSERT(G_HeroAwaitsRevival(f.hero));
    T_ASSERT(!G_QueueHeroRevive(f.altar, f.hero));
    T_ASSERT(!G_HeroIsReviving(f.hero));
    T_EQ(rf_gold(&f), RF_START);
    T_EQ(rf_food(&f), RF_CAP);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 6;
    T_ASSERT(G_QueueHeroRevive(f.altar, f.hero));
    T_EQ(rf_gold(&f), RF_START - 170);
    T_EQ(rf_food(&f), 11);
    T_ASSERT(G_CancelHeroRevive(f.altar, f.hero));
    T_EQ(rf_gold(&f), RF_START);
    T_EQ(rf_food(&f), 6);
    T_ASSERT(G_QueueHeroRevive(f.altar, f.hero));
    T_EQ(rf_food(&f), 11);
    T_ASSERT(G_ReviveHero(f.hero, 600, 200));
    T_EQ(rf_food(&f), 11);
    rf_restore(f);
}

/* A Hero set to use no food (SetUnitUseFood false) is refused at 12 of 12 all the same: 1.29.2 checks the type's
 * food. */
TEST(wc3_revive_food, a_hero_using_no_food_is_still_refused_at_the_cap) {
    rfFix_t f = rf_install(RF_CAP);
    G_SetUnitUseFood(f.hero, false);
    T_ASSERT(!G_QueueHeroRevive(f.altar, f.hero));
    T_EQ(rf_gold(&f), RF_START);
    T_EQ(rf_food(&f), RF_CAP);
    rf_restore(f);
}

/* The Tavern's awakening, the player's click on its card button: refused at 12 of 12, nothing charged; at 6 of 12 the
 * Paladin stands at once with its 5 food (11 of 12). */
TEST(wc3_revive_food, a_tavern_needs_food) {
    rfFix_t f = rf_install(RF_CAP);
    char command[32];
    snprintf(command, sizeof(command), "awaken:%u", (unsigned)f.hero->s.number);
    G_ClientCommand(f.clent, 2, (cstring_t[]){ "button", command });
    T_ASSERT(M_IsDead(f.hero));
    T_EQ(rf_gold(&f), RF_START);
    T_EQ(rf_food(&f), RF_CAP);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 6;
    G_ClientCommand(f.clent, 2, (cstring_t[]){ "button", command });
    T_ASSERT(!M_IsDead(f.hero));
    T_EQ(rf_food(&f), 11);
    rf_restore(f);
}

/* ReviveHero is a trigger action: in 1.29.2 it brings the Hero back at 12 of 12, to 17. */
TEST(wc3_revive_food, revive_hero_goes_over_the_cap) {
    rfFix_t f = rf_install(RF_CAP);
    T_ASSERT(G_ReviveHero(f.hero, 600, 200));
    T_EQ(rf_food(&f), RF_CAP + 5);
    rf_restore(f);
}
#endif
