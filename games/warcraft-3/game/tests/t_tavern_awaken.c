#ifdef BZ_TESTS

/* 1.29.2's Tavern (ntav: Ane2,Avul,Aawa) brings a dead hero of the customer's player back at once: MiscGame.txt
 * prices it with the Awaken* factors and the HeroMaxAwakenCost* caps, and the hero returns with
 * HeroAwakenLifeFactor of its life and the HeroAwakenMana* share of its mana. The engine registered Aawa as a
 * passive stub and read none of those keys, so a player without an Altar could not get a hero back. */

#include "../g_local.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

enum {
    AWA_HERO = MAKEFOURCC('H','p','a','l'),
    AWA_ODD = MAKEFOURCC('H','o','d','d'), // a hero with a non-stock price, for the non-stock factors
    AWA_TAVERN = MAKEFOURCC('n','t','a','v'),
    AWA_ALTAR = MAKEFOURCC('h','a','l','t'),
    AWA_LIFE = 650, // hit points; the fixture heroes' most
    AWA_MANA = 300, // mana; the fixture heroes' most
    AWA_START = 5000, // gold and lumber the player starts each test with
};

/* Hpal is the retail Paladin's price (425 gold, 100 lumber); Hodd's is not a retail one. */
static const char awa_balance_slk[] =
    "ID;PWXL;N;E\nB;X11;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\nC;X5;K\"bldtm\"\n"
    "C;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\nC;X9;K\"AGI\"\nC;X10;K\"INT\"\nC;X11;K\"mana0\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\nC;X9;K13\nC;X10;K17\nC;X11;K100\n"
    "C;X1;Y3;K\"Hodd\"\nC;X2;K400\nC;X3;K90\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\nC;X9;K13\nC;X10;K17\nC;X11;K120\n"
    "C;X1;Y4;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\nE\n";
static const char awa_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"Hodd\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* HumanUnitStrings.txt's shape: a hero has a Revivetip for the Altar and an Awakentip for the Tavern. */
static const char awa_profile_slk[] =
    "ID;PWXL;N;E\nB;X4;Y4;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Revivetip\"\nC;X3;K\"Awakentip\"\nC;X4;K\"Revive\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"Revive at the altar\"\nC;X3;K\"Wake the Paladin\"\n"
    "C;X1;Y3;K\"Hodd\"\nC;X2;K\"Revive at the altar\"\nC;X3;K\"Wake the odd one\"\n"
    "C;X1;Y4;K\"halt\"\nC;X4;K\"1\"\nE\n";
/* Ane2 as in AbilityData.slk: code Aneu, a 450 customer radius (DataA1) and any unit as customer (DataB1 = 16). */
static const char awa_ability_slk[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;Y2;X2;K\"Aneu\"\nC;Y2;X3;K450\nC;Y2;X4;K16\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"Aawa\"\nC;Y3;X2;K\"Aawa\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nE\n";
static const char awa_config[] =
    "[Hpal]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroPaladin.blp\n"
    "[Hodd]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroPaladin.blp\n";
/* MiscGame.txt's values in 1.29.2, with the Altar's keys the shared helper also reads. */
static const char awa_misc_stock[] =
    "[Misc]\nHeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroReviveManaStart=1\nHeroReviveManaFactor=0.0\nHeroReviveLifeFactor=1.0\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";
/* None of the stock values, so a price or a returning stat proves which key was read. */
static const char awa_misc_odd[] =
    "[Misc]\nHeroMaxAwakenCostGold=490\nHeroMaxAwakenCostLumber=50\n"
    "HeroReviveManaStart=1\nHeroReviveManaFactor=0.0\nHeroReviveLifeFactor=1.0\n"
    "HeroAwakenManaStart=0.5\nHeroAwakenManaFactor=0.1\nHeroAwakenLifeFactor=0.25\n"
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "AwakenBaseFactor=.5\nAwakenLevelFactor=.25\nAwakenBaseLumberFactor=.3\nAwakenLumberLevelFactor=.1\n"
    "AwakenMaxFactor=1.2\n";

static UnitAbilities_t const awa_tavern_abilities = { .abilList = "Ane2,Avul,Aawa" };
static UnitAbilities_t const awa_shop_abilities = { .abilList = "Ane2,Avul" }; /* a neutral shop without Awaken */
static UnitProfile_t awa_tavern_profile = { .sellUnits = "Nalc" };

/* The swapped-in tables of one test, what they replaced, and the player at the Tavern. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *ability, *old_balance, *old_ui, *old_profile, *old_ability;
    stbIniCache_t old_misc;
    edict_t *clent, *tavern, *patron;
    gameClient_t *client;
} awaFix_t;

static edict_t *awa_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 100.0f;
    gi.LinkEntity(unit);
    return unit;
}

/* A neutral building beside the player's peasant (the customer), selected by the player. */
static awaFix_t awa_install(cstring_t misc, UnitAbilities_t const *abilities) {
    awaFix_t f = { parse_slk_string(awa_balance_slk), parse_slk_string(awa_ui_slk), parse_slk_string(awa_profile_slk),
                   parse_slk_string(awa_ability_slk) };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_ability = G_SetSLKRows("AbilityData", f.ability);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    G_TestPushAbilityConfig(awa_config);
    f.clent = &g_edicts[0];
    f.client = f.clent->client = &game.clients[0];
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = AWA_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = AWA_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.tavern = alloc_test_unit(AWA_TAVERN, 0, 0);
    f.tavern->data.UnitProfile = &awa_tavern_profile;
    f.tavern->data.UnitAbilities = abilities;
    f.tavern->s.player = PLAYER_NEUTRAL_PASSIVE;
    f.tavern->collision = 32.0f;
    gi.LinkEntity(f.tavern);
    f.patron = awa_unit(MAKEFOURCC('h','p','e','a'), 100, 0);
    f.patron->movetype = MOVETYPE_STEP;
    G_SelectEntity(f.client, f.tavern);
    return f;
}

static void awa_restore(awaFix_t f) {
    reset_entities();
    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetSLKRows("AbilityData", f.old_ability);
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.ability);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *awa_hero(uint32_t class_id, float x, uint32_t player, uint32_t level) {
    edict_t *hero = awa_unit(class_id, x, player);
    hero->health.value = hero->health.max_value = AWA_LIFE;
    hero->mana.value = hero->mana.max_value = AWA_MANA;
    hero->unit_state->hero.level = level;
    return hero;
}

/* A hero that died far from the Tavern and dissipated, through the game's own death and decay. */
static edict_t *awa_dead_hero(uint32_t class_id, uint32_t player, uint32_t level) {
    edict_t *hero = awa_hero(class_id, 2000, player, level);
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(hero);
    return hero;
}

/* The Tavern's card button that awakens this hero, as the selected Tavern's command card builds it. */
static gameCommandButton_t const *awa_button(awaFix_t const *f, edict_t const *hero) {
    static gameCommandButton_t buttons[12];
    char command[32];
    shopItemButtonsParams_t card = { .client = f->client, .shop = f->tavern, .buttons = buttons, .max_buttons = 12 };
    uint8_t const count = G_GetShopButtons(&card);
    snprintf(command, sizeof(command), "awaken:%u", (unsigned)hero->s.number);
    FOR_LOOP(i, count) {
        if (!strcmp(buttons[i].command, command)) return &buttons[i];
    }
    return NULL;
}

/* The click on that button: the client's "button awaken:<entity>" command with the Tavern selected. */
static void awa_click(awaFix_t const *f, edict_t const *hero) {
    char command[32];
    snprintf(command, sizeof(command), "awaken:%u", (unsigned)hero->s.number);
    G_ClientCommand(f->clent, 2, (cstring_t[]){ "button", command });
}

static uint32_t awa_gold(awaFix_t const *f) { return f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static uint32_t awa_lumber(awaFix_t const *f) { return f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER]; }

/* Retail's level 5 Paladin: 425 * (0.8 + 0.2 * 4) = 680 gold and 100 * 1.6 = 160 lumber, alive at once beside the
 * Tavern with half its life and no mana, and the revive events a map's triggers wait for. */
TEST(wc3_tavern_awaken, dead_hero_is_bought_back_at_once_for_the_awaken_price) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *hero = awa_dead_hero(AWA_HERO, 0, 5);
    gameCommandButton_t const *button = awa_button(&f, hero);
    char tooltip[512];

    T_ASSERT(G_HeroAwaitsRevival(hero));
    T_NOT_NULL(button);
    if (button) {
        T_ASSERT(!button->disabled);
        T_STREQ(button->tooltip, "Wake the Paladin");
        UI_FormatTooltip(button->command, button->tooltip, button->ubertip, 0, tooltip, sizeof(tooltip));
        T_ASSERT(strstr(tooltip, "> 680 ") && strstr(tooltip, "> 160 "));
    }
    T_ASSERT(run_test_jass(
        /* common.j's two revive events, which the fixture's short common.j leaves out */
        "globals\n  integer udg_Started = 0\n  integer udg_Finished = 0\n"
        "  constant playerunitevent EVENT_PLAYER_HERO_REVIVE_START = ConvertPlayerUnitEvent(44)\n"
        "  constant playerunitevent EVENT_PLAYER_HERO_REVIVE_FINISH = ConvertPlayerUnitEvent(46)\nendglobals\n"
        "function on_start takes nothing returns nothing\n  set udg_Started = udg_Started + 1\nendfunction\n"
        "function on_finish takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitTypeId(GetRevivingUnit()) == 'Hpal', \"wrong hero\")\n"
        "  call BJassAssert(GetWidgetLife(GetRevivingUnit()) > 0, \"hero not alive in its event\")\n"
        "  set udg_Finished = udg_Finished + 1\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(udg_Started == 1, \"revive start did not fire once\")\n"
        "  call BJassAssert(udg_Finished == 1, \"revive finish did not fire once\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger s = CreateTrigger()\n  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_HERO_REVIVE_START, null)\n"
        "  call TriggerAddAction(s, function on_start)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_HERO_REVIVE_FINISH, null)\n"
        "  call TriggerAddAction(t, function on_finish)\nendfunction\n"));
    awa_click(&f, hero);
    T_EQ(awa_gold(&f), AWA_START - 680);
    T_EQ(awa_lumber(&f), AWA_START - 160);
    T_ASSERT(!M_IsDead(hero) && !(hero->svflags & SVF_DEADMONSTER));
    T_ASSERT(!(hero->s.renderfx & RF_HIDDEN) && !(hero->s.flags & EF_NOT_SELECTABLE));
    T_ASSERT(!G_HeroAwaitsRevival(hero) && !G_HeroIsReviving(hero));
    T_FEQ(hero->health.value, AWA_LIFE * 0.5f, 0.01f);
    T_FEQ(hero->mana.value, 0.0f, 0.01f);
    T_EQ(hero->unit_state->hero.level, 5);
    T_ASSERT(Vector2_distance(&hero->s.origin2, &f.tavern->s.origin2) < 512.0f);
    T_NULL(awa_button(&f, hero)); /* alive again: nothing left to awaken */
    G_RunEvents(); jass_runevents(level.vm);
    jass_callbyname(level.vm, "verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    awa_restore(f);
}

/* One gold or one lumber short: the button stays clickable (1.29.2, #2812), the click is refused, nothing is charged,
 * and the hero stays dead. A hero token pays for a new hero only, never for this. */
TEST(wc3_tavern_awaken, refused_without_the_gold_or_the_lumber) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *hero = awa_dead_hero(AWA_HERO, 0, 5);
    gameCommandButton_t const *button;

    f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 1;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 679;
    button = awa_button(&f, hero);
    T_ASSERT(button && !button->disabled);
    awa_click(&f, hero);
    T_ASSERT(M_IsDead(hero) && G_HeroAwaitsRevival(hero));
    T_EQ(awa_gold(&f), 679);
    T_EQ(awa_lumber(&f), AWA_START);

    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 680;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 159;
    button = awa_button(&f, hero);
    T_ASSERT(button && !button->disabled);
    awa_click(&f, hero);
    T_ASSERT(M_IsDead(hero));
    T_EQ(awa_gold(&f), 680);
    T_EQ(awa_lumber(&f), 159);

    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 160;
    button = awa_button(&f, hero);
    T_ASSERT(button && !button->disabled);
    awa_click(&f, hero);
    T_ASSERT(!M_IsDead(hero));
    T_EQ(awa_gold(&f), 0);
    T_EQ(awa_lumber(&f), 0);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS], 1);
    awa_restore(f);
}

/* Only a dead, dissipated hero of the player at the Tavern is offered: not a living one, not one whose corpse still
 * lies there, not another player's, and not at a neutral shop that lacks Aawa. A forged click is refused alike. */
TEST(wc3_tavern_awaken, offered_only_for_the_players_own_dead_hero_at_a_building_with_aawa) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *alive = awa_hero(AWA_HERO, 300, 0, 5), *corpse = awa_hero(AWA_HERO, 400, 0, 5);
    edict_t *foreign = awa_dead_hero(AWA_HERO, 1, 5), *own = awa_dead_hero(AWA_HERO, 0, 5);

    unit_die(corpse, NULL);
    T_NULL(awa_button(&f, alive));
    T_NULL(awa_button(&f, corpse));
    T_NULL(awa_button(&f, foreign));
    T_NOT_NULL(awa_button(&f, own));
    awa_click(&f, alive);
    awa_click(&f, corpse);
    awa_click(&f, foreign);
    T_ASSERT(!M_IsDead(alive) && M_IsDead(corpse) && M_IsDead(foreign));
    T_FEQ(alive->health.value, (float)AWA_LIFE, 0.01f);
    T_EQ(awa_gold(&f), AWA_START);

    f.tavern->data.UnitAbilities = &awa_shop_abilities;
    T_NULL(awa_button(&f, own));
    awa_click(&f, own);
    T_ASSERT(M_IsDead(own));
    T_EQ(awa_gold(&f), AWA_START);
    awa_restore(f);
}

/* The Tavern serves a customer: with no unit of the player in Ane2's radius the button is greyed and the click
 * refused, as for hiring. A hero an Altar is already reviving is that Altar's and is not offered here. */
TEST(wc3_tavern_awaken, needs_a_customer_and_leaves_an_altars_revival_alone) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *hero = awa_dead_hero(AWA_HERO, 0, 5), *altar = awa_unit(AWA_ALTAR, 1500, 0); /* outside Ane2's radius */
    gameCommandButton_t const *button;
    vec2_t const near = f.patron->s.origin2;

    f.patron->s.origin2.x = 1600;
    gi.LinkEntity(f.patron);
    button = awa_button(&f, hero);
    T_ASSERT(button && button->disabled);
    awa_click(&f, hero);
    T_ASSERT(M_IsDead(hero));
    T_EQ(awa_gold(&f), AWA_START);

    f.patron->s.origin2 = near;
    gi.LinkEntity(f.patron);
    T_ASSERT(G_QueueHeroRevive(altar, hero));
    T_EQ(awa_gold(&f), AWA_START - 340); /* the Altar's price: 425 * (0.4 + 0.1 * 4) */
    T_NULL(awa_button(&f, hero));
    awa_click(&f, hero);
    T_ASSERT(M_IsDead(hero) && G_HeroIsReviving(hero) && altar->build == hero);
    T_EQ(awa_gold(&f), AWA_START - 340);

    T_ASSERT(G_CancelHeroRevive(altar, hero));
    T_EQ(awa_gold(&f), AWA_START);
    awa_click(&f, hero);
    T_ASSERT(!M_IsDead(hero));
    T_EQ(awa_gold(&f), AWA_START - 680);
    awa_restore(f);
}

/* 1.29.2 prints the Hero's level on the button while a customer stands by, and nothing on the greyed one (#3239). */
TEST(wc3_tavern_awaken, button_shows_the_heros_level_to_a_customer) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *hero = awa_dead_hero(AWA_HERO, 0, 5);
    gameCommandButton_t const *button = awa_button(&f, hero);

    T_ASSERT(button && button->number == 5);
    f.patron->s.origin2.x = 1600; /* outside Ane2's radius */
    gi.LinkEntity(f.patron);
    button = awa_button(&f, hero);
    T_ASSERT(button && button->disabled && button->number == 0);
    awa_restore(f);
}

/* A dead Hero keeps its cell when one before it is awakened, as 1.29.2's Tavern leaves the gap open (#3239). The
 * buttons closed up to the first free cells. */
TEST(wc3_tavern_awaken, button_keeps_its_cell_after_another_hero_lives) {
    awaFix_t f = awa_install(awa_misc_stock, &awa_tavern_abilities);
    edict_t *first = awa_dead_hero(AWA_HERO, 0, 1), *second = awa_dead_hero(AWA_HERO, 0, 1);
    gameCommandButton_t const *button = awa_button(&f, second);

    T_ASSERT(button && button->x == 1 && button->y == 0);
    awa_click(&f, first);
    T_ASSERT(!M_IsDead(first));
    button = awa_button(&f, second);
    T_ASSERT(button && button->x == 1 && button->y == 0);
    awa_restore(f);
}

/* Non-stock keys on a non-stock price (400 gold, 90 lumber, 120 starting mana). Level 2 is under every cap:
 * 400 * (0.5 + 0.25) = 300 and 90 * (0.3 + 0.1) = 36. At level 4 AwakenMaxFactor holds gold at 400 * 1.2 = 480
 * (500 without it) and HeroMaxAwakenCostLumber holds lumber at 50 (54 without it). The hero returns with a quarter
 * of its life and 300 * 0.1 + 120 * 0.5 = 90 mana. */
TEST(wc3_tavern_awaken, price_and_returning_stats_follow_the_authored_keys) {
    awaFix_t f = awa_install(awa_misc_odd, &awa_tavern_abilities);
    edict_t *low = awa_dead_hero(AWA_ODD, 0, 2), *high = awa_dead_hero(AWA_ODD, 0, 4);
    uint32_t gold = 0, lumber = 0;

    T_ASSERT(G_HeroAwakenCost(low, &gold, &lumber));
    T_EQ(gold, 300);
    T_EQ(lumber, 36);
    awa_click(&f, high);
    T_EQ(awa_gold(&f), AWA_START - 480);
    T_EQ(awa_lumber(&f), AWA_START - 50);
    T_ASSERT(!M_IsDead(high));
    T_FEQ(high->health.value, AWA_LIFE * 0.25f, 0.01f);
    T_FEQ(high->mana.value, 90.0f, 0.01f);
    T_ASSERT(M_IsDead(low));
    awa_restore(f);
}

#endif
