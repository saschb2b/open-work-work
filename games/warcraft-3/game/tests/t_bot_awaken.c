#ifdef BZ_TESTS

/* Issue #579 asked whether a computer awakens its dead Hero at a Tavern. 1.29.2 does not: a Human computer whose
 * Altar was removed, with 2000 gold and 1000 lumber and its own Footman at a Tavern in its base beside its dead,
 * dissipated Paladin, left it dead for 324 s while its gold grew to 5190 (tools/parity/probes/ai-tavern-awaken.j).
 * This pins that the bot's SetProduce for the dead Hero buys nothing at the Tavern either. */

#include "../g_local.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    BAW_HERO = MAKEFOURCC('H','p','a','l'),
    BAW_TAVERN = MAKEFOURCC('n','t','a','v'),
    BAW_GUARD = MAKEFOURCC('h','f','o','o'), // the computer's customer at the Tavern, as in the probe
    BAW_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    BAW_GOLD = 2000, // gold; the probe's, more than the 680 a level 5 Paladin's awakening costs
    BAW_LUMBER = 1000, // lumber; the probe's
};

static const char baw_balance_slk[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\nC;X9;K\"AGI\"\nC;X10;K\"INT\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K22\nC;X9;K13\nC;X10;K17\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K420\nC;X5;K20\nC;X7;K2\nE\n";
static const char baw_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* Ane2 and Aawa as in AbilityData.slk: a 450 customer radius, any unit as customer. */
static const char baw_ability_slk[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;Y2;X2;K\"Aneu\"\nC;Y2;X3;K450\nC;Y2;X4;K16\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"Aawa\"\nC;Y3;X2;K\"Aawa\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nE\n";
/* MiscGame.txt's Awaken keys in 1.29.2. */
static const char baw_misc[] =
    "[Misc]\nHeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "ReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";

static UnitAbilities_t const baw_tavern_abilities = { .abilList = "Ane2,Avul,Aawa" };

static edict_t *baw_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 420.0f;
    gi.LinkEntity(unit);
    return unit;
}

/* The probe's scene: no Altar, a Tavern with the computer's Footman at it and the computer's level 5 Paladin dead
 * and dissipated beside it, then SetProduce(1, Paladin) twice, as human.ai's hero line asks every pass. */
TEST(wc3_bot_awaken, a_computer_without_an_altar_awakens_no_hero_at_a_tavern) {
    slkTestData_t *balance = parse_slk_string(baw_balance_slk), *ui = parse_slk_string(baw_ui_slk);
    slkTestData_t *ability = parse_slk_string(baw_ability_slk), *old_balance, *old_ui, *old_ability;
    gameClient_t *client = &game.clients[BAW_PLAYER];
    player_t *player = &client->ps;
    stbIniCache_t old_misc = game.config.misc;
    edict_t *tavern, *hero;

    reset_entities();
    setup_test_world();
    old_balance = G_SetSLKRows("UnitBalance", balance);
    old_ui = G_SetSLKRows("UnitUI", ui);
    old_ability = G_SetSLKRows("AbilityData", ability);
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, baw_misc);
    client->ps.number = BAW_PLAYER;
    client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    memset(client->tech, 0, sizeof(client->tech));
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = BAW_GOLD;
    player->stats[PLAYERSTATE_RESOURCE_LUMBER] = BAW_LUMBER;
    player->stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    G_SetPlayerTechMaxAllowed(client, BAW_HERO, 1); /* Blizzard.j's bj_MELEE_HERO_TYPE_LIMIT */
    tavern = alloc_test_unit(BAW_TAVERN, 0, 0);
    tavern->data.UnitAbilities = &baw_tavern_abilities;
    tavern->s.player = PLAYER_NEUTRAL_PASSIVE;
    tavern->collision = 32.0f;
    gi.LinkEntity(tavern);
    baw_unit(BAW_GUARD, 100, BAW_PLAYER);
    hero = baw_unit(BAW_HERO, 128, BAW_PLAYER);
    hero->health.value = hero->health.max_value = 650.0f;
    hero->unit_state->hero.level = 5;
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(hero);

    T_ASSERT(G_HeroCanBeAwakenedAt(client, tavern, hero));
    T_ASSERT(G_BotStart(player, "test_hero_revive_idle.ai", BOT_MELEE));
    G_BotRunFrame();
    T_ASSERT(!G_BotProduce(player, 1, BAW_HERO, -1));
    T_ASSERT(!G_BotProduce(player, 1, BAW_HERO, -1));
    T_ASSERT(G_HeroAwaitsRevival(hero));
    T_ASSERT(hero->svflags & SVF_DEADMONSTER);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], BAW_GOLD);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_LUMBER], BAW_LUMBER);

    G_BotStop(BAW_PLAYER);
    reset_entities();
    memset(client->tech, 0, sizeof(client->tech));
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = old_misc;
    G_SetSLKRows("AbilityData", old_ability);
    G_SetSLKRows("UnitUI", old_ui);
    G_SetSLKRows("UnitBalance", old_balance);
    free_slk_rows(ability);
    free_slk_rows(ui);
    free_slk_rows(balance);
}

#endif
