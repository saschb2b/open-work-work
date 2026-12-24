#ifdef BZ_TESTS
/* Hard and Master, the two computer levels that 1.29.2 does not have (#2139): which script plays them, what the income and
 * the other scripts see of them, and Open Work Work's own script at play (docs/games/warcraft-3/master-computer.md). */
#include "t_captain_fixture.h"
#include "ai/bot_master.h"
#include "ai/bot_release.h"
#include "common/mpq.h"
#include "core/map_control.h"
#include "games/warcraft-3/common/difficulty.h"
#include "units/income.h"

#define OMC_ERRORS 8 // errors; how many of the script's the failing test prints
#define OMC_TOWN 1200.0f // distance; the computer's town west of the middle and its enemy's east of it
#define OMC_WIDE 256 // path cells a side of a world of 8192 units, for a longer way than the captain's fixture has
#define OMC_ALLY 3 // player slot; the computer's ally, another computer
#define OMC_GHOUL MAKEFOURCC('u','g','h','o')

/* The Heroes and soldiers of omc_races, which the fixture archive does not have: gold, lumber, food and seconds. The script tells by
 * the food who is in the game at all, because Reign of Chaos has not everybody. */
static const char omc_units_slk[] =
    "ID;PWXL;N;E\nB;X5;Y10;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fused\"\nC;X5;K\"bldtm\"\n"
    "C;X1;Y2;K\"Hamg\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K55\n"
    "C;X1;Y3;K\"Ofar\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K55\n"
    "C;X1;Y4;K\"Udea\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K55\n"
    "C;X1;Y5;K\"Edem\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K55\n"
    "C;X1;Y6;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K2\nC;X5;K20\n"
    "C;X1;Y7;K\"ogru\"\nC;X2;K200\nC;X3;K0\nC;X4;K3\nC;X5;K30\n"
    "C;X1;Y8;K\"ucry\"\nC;X2;K215\nC;X3;K40\nC;X4;K3\nC;X5;K30\n"
    "C;X1;Y9;K\"earc\"\nC;X2;K130\nC;X3;K10\nC;X4;K2\nC;X5;K20\n"
    "C;X1;Y10;K\"ugho\"\nC;X2;K120\nC;X3;K0\nC;X4;K2\nC;X5;K18\nE\n";
/* What brings a Hero back, which it does not have either: the Altar's Revive=1 and MiscGame.txt's factors. */
static const char omc_misc[] =
    "[Misc]\nReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\nHeroMaxReviveCostLumber=0\n";
static UnitProfile_t const omc_altar = { .revive = "1" };

/* What sets the levels apart, by wc3AiDifficulty_t: the level other scripts read, and the gold a trip of 10 brings in. */
static struct { uint32_t read, gold; bool ours; } const omc_levels[WC3_AI_DIFFICULTY_COUNT] = {
    [WC3_AI_DIFFICULTY_NEWBIE] = { WC3_AI_DIFFICULTY_NEWBIE, 10, false },
    [WC3_AI_DIFFICULTY_NORMAL] = { WC3_AI_DIFFICULTY_NORMAL, 10, false },
    [WC3_AI_DIFFICULTY_INSANE] = { WC3_AI_DIFFICULTY_INSANE, 20, false },
    [WC3_AI_DIFFICULTY_HARD] = { WC3_AI_DIFFICULTY_NORMAL, 10, true },
    [WC3_AI_DIFFICULTY_MASTER] = { WC3_AI_DIFFICULTY_INSANE, 20, true },
};

static cstring_t omc_script(uint32_t level, cstring_t asked) {
    game.clients[CAPT_BOT].jass.ai_difficulty = level;
    return G_BotMeleeScript(&game.clients[CAPT_BOT].ps, asked);
}

TEST(wc3_ai_master, only_our_levels_play_our_script_and_only_for_a_race_script) {
    static cstring_t const races[] = { "human.ai", "orc.ai", "undead.ai", "elf.ai", "Human.ai" };
    FOR_LOOP(level, WC3_AI_DIFFICULTY_COUNT) {
        FOR_LOOP(i, sizeof(races) / sizeof(*races))
            T_STREQ(omc_script(level, races[i]), omc_levels[level].ours ? "OpenWorkWork.ai" : races[i]);
        T_STREQ(omc_script(level, "h02_red.ai"), "h02_red.ai");
        T_STREQ(omc_script(level, "Scripts\\human.ai"), "Scripts\\human.ai");
    }
}

/* The editor's Test Map steps through the levels in this order, so each has to be there once. */
TEST(wc3_ai_master, the_ranks_hold_every_level_once) {
    uint32_t seen = 0;
    FOR_LOOP(i, WC3_AI_DIFFICULTY_COUNT) seen |= 1u << wc3_ai_ranks[i];
    T_EQ(seen, (1u << WC3_AI_DIFFICULTY_COUNT) - 1);
    T_EQ(wc3_ai_ranks[2], WC3_AI_DIFFICULTY_HARD); /* between 1.29.2's Normal and Insane */
}

/* MapOverlay.w3x brings an elf.ai and no other race's. */
TEST(wc3_ai_master, a_maps_own_computer_is_not_replaced) {
    handle_t archive = NULL;
    uint32_t size = 0;
    handle_t bytes = Game_ReadFile("Maps\\MapOverlay.w3x", &size);
    T_NOT_NULL(bytes);
    T_ASSERT(SFileOpenArchiveFromMemory(bytes, size, 0, &archive));
    gi.SetPriorityArchive(archive);
    for (uint32_t level = WC3_AI_DIFFICULTY_HARD; level <= WC3_AI_DIFFICULTY_MASTER; level++) {
        T_STREQ(omc_script(level, "elf.ai"), "elf.ai");
        T_STREQ(omc_script(level, "human.ai"), "OpenWorkWork.ai");
    }
    gi.SetPriorityArchive(NULL);
    SFileCloseArchive(archive);
    gi.MemFree(bytes);
}

/* GetAIDifficulty has three values, and a map's script compares with each of them. Ours read as the one with their income. */
TEST(wc3_ai_master, scripts_read_a_level_of_1_29_2) {
    reset_entities();
    setup_test_world();
    game.clients[1].jass.ai_difficulty = WC3_AI_DIFFICULTY_MASTER;
    game.clients[2].jass.ai_difficulty = WC3_AI_DIFFICULTY_HARD;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetAIDifficulty(Player(1)) == AI_DIFFICULTY_INSANE, \"insane\")\n"
        "  call BJassAssert(GetAIDifficulty(Player(2)) == AI_DIFFICULTY_NORMAL, \"normal\")\n"
        "endfunction\n"));
    FOR_LOOP(level, WC3_AI_DIFFICULTY_COUNT) T_EQ(WC3_ScriptAiDifficulty(level), omc_levels[level].read);
}

TEST(wc3_ai_master, a_masters_workers_bring_in_what_an_insanes_do) {
    reset_entities();
    setup_test_world();
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    gameClient_t *client = &game.clients[CAPT_BOT];
    client->jass.controller = MAP_CONTROL_COMPUTER;
    client->ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = 100;
    FOR_LOOP(level, WC3_AI_DIFFICULTY_COUNT) {
        client->jass.ai_difficulty = level;
        T_EQ(G_CreditResourceIncome(&client->ps, worker, PLAYERSTATE_RESOURCE_GOLD, 10), omc_levels[level].gold);
    }
}

/* A lobby seats every level. One value more is nobody's, and the game plays Normal for it. */
TEST(wc3_ai_master, a_lobby_slot_seats_each_level) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(difficulty, WC3_AI_DIFFICULTY_COUNT + 1) {
        info->players[1] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeComputer, .handicap = 100,
                                          .difficulty = difficulty };
        G_InitMapPlayer(g_edicts + 1, info, 1);
        T_EQ(game.clients[1].jass.ai_difficulty, difficulty < WC3_AI_DIFFICULTY_COUNT ? difficulty : WC3_AI_DIFFICULTY_NORMAL);
    }
}

/* The game finds an undeclared name or a call with an argument too few only when it plays that line. */
TEST(wc3_ai_master, every_name_in_the_script_is_declared) {
    static cstring_t const files[] = { "Scripts\\common.j", "Scripts\\common.ai", "Scripts\\OpenWorkWork.ai" };
    jassSource_t src[sizeof(files) / sizeof(*files)] = { 0 };
    jassCheckError_t errors[OMC_ERRORS];
    G_InitJassHost(); /* the checker's memory; no computer has started yet when this runs alone */
    FOR_LOOP(i, sizeof(files) / sizeof(*files)) {
        src[i].text = Game_ReadFile(files[i], &src[i].size);
        T_NOT_NULL(src[i].text);
        if (!src[i].text) return;
    }
    uint32_t const count = jass_check(src, sizeof(files) / sizeof(*files), errors, OMC_ERRORS);
    FOR_LOOP(i, MIN(count, OMC_ERRORS))
        fprintf(stderr, "%s:%u: %s %s\n", files[errors[i].source], (unsigned)errors[i].line, jass_checkname(errors[i].code), errors[i].name);
    T_EQ(count, 0);
    FOR_LOOP(i, sizeof(files) / sizeof(*files)) gi.MemFree((handle_t)src[i].text);
}

typedef struct {
    playerRace_t race;
    uint32_t hall, worker, hero, soldier;
} omcRace_t;

static edict_t *omc_unit(uint32_t id, uint32_t player, vec2_t at) {
    edict_t *unit = capt_unit(at.x, at.y, player);
    unit->class_id = id;
    return unit;
}

static edict_t *omc_hall(uint32_t id, uint32_t player, float x) {
    edict_t *hall = alloc_test_unit(id, x, 0);
    hall->s.player = player;
    hall->s.flags |= EF_BUILDING;
    hall->svflags |= SVF_MONSTER;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL; /* what makes it a town, where a computer gathers */
    hall->health.value = hall->health.max_value = 1500;
    return hall;
}

static void omc_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
}

/* This test's rows of UnitBalance and those they stand in for, from omc_begin to omc_end. */
static slkTestData_t *omc_units, *omc_stock;

/* A town of the race with a Hero and four soldiers for a Hard or a Master computer, and an enemy who has a hall and two
 * Footmen. */
static bot_t *omc_begin(omcRace_t const *it, uint32_t rank) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    capt_world(NULL);
    omc_units = parse_slk_string(omc_units_slk);
    omc_stock = G_SetSLKRows("UnitBalance", omc_units);
    info = (mapInfo_t *)level.mapinfo;
    level.time = 1000;
    info->players[CAPT_BOT].playerType = kPlayerTypeComputer;
    info->players[CAPT_FOE].playerType = kPlayerTypeHuman;
    game.clients[CAPT_BOT].mapplayer = info->players + CAPT_BOT;
    game.clients[CAPT_FOE].mapplayer = info->players + CAPT_FOE;
    game.clients[CAPT_BOT].jass.ai_difficulty = rank;
    player->race = it->race;
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, player, ALLIANCE_PASSIVE, false);
    omc_hall(it->hall, CAPT_BOT, -OMC_TOWN);
    omc_hall(MAKEFOURCC('h','t','o','w'), CAPT_FOE, OMC_TOWN);
    FOR_LOOP(i, 5) omc_unit(it->worker, CAPT_BOT, MAKE(vec2_t, -OMC_TOWN + 64.0f * i, 300));
    omc_unit(it->hero, CAPT_BOT, MAKE(vec2_t, -OMC_TOWN, -300));
    FOR_LOOP(i, 4) omc_unit(it->soldier, CAPT_BOT, MAKE(vec2_t, -OMC_TOWN + 64.0f * i, -400));
    FOR_LOOP(i, 2) omc_unit(CAPT_FOOT, CAPT_FOE, MAKE(vec2_t, OMC_TOWN, -200.0f - 64.0f * i));
    T_ASSERT(G_BotStart(player, G_BotMeleeScript(player, "human.ai"), BOT_MELEE));
    T_STREQ(level.bots[CAPT_BOT].script, "Scripts\\OpenWorkWork.ai");
    return level.bots + CAPT_BOT;
}

static void omc_end(void) {
    G_BotStop(CAPT_BOT);
    reset_entities();
    G_SetSLKRows("UnitBalance", omc_stock);
    free_slk_rows(omc_units);
}

/* The rows of AbilityData that make a Gold Mine one and a Ghoul cut, which the fixture archive does not have either, and those they stand
 * in for, from omc_dig_begin to omc_dig_end. */
static slkTestData_t *omc_dig, *omc_dig_stock;

static void omc_dig_begin(void) {
    omc_dig = parse_slk_string("C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Rng1\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\nC;X6;K\"Dur1\"\n"
                               "C;Y2;X1;K\"Ahrl\"\nC;X2;K\"Ahrl\"\nC;X3;K128\nC;X4;K3\nC;X5;K20\nC;X6;K1\n"
                               "C;Y3;X1;K\"Agld\"\nC;X2;K\"Agld\"\nE\n");
    omc_dig_stock = G_SetSLKRows("AbilityData", omc_dig);
}

static void omc_dig_end(void) {
    G_SetSLKRows("AbilityData", omc_dig_stock);
    free_slk_rows(omc_dig);
}

static omcRace_t const omc_races[] = {
    { kPlayerRaceHuman, MAKEFOURCC('h','t','o','w'), MAKEFOURCC('h','p','e','a'), MAKEFOURCC('H','a','m','g'), MAKEFOURCC('h','f','o','o') },
    { kPlayerRaceOrc, MAKEFOURCC('o','g','r','e'), MAKEFOURCC('o','p','e','o'), MAKEFOURCC('O','f','a','r'), MAKEFOURCC('o','g','r','u') },
    { kPlayerRaceUndead, MAKEFOURCC('u','n','p','l'), MAKEFOURCC('u','a','c','o'), MAKEFOURCC('U','d','e','a'), MAKEFOURCC('u','c','r','y') },
    { kPlayerRaceNightElf, MAKEFOURCC('e','t','o','l'), MAKEFOURCC('e','w','s','p'), MAKEFOURCC('E','d','e','m'), MAKEFOURCC('e','a','r','c') },
};

/* An error stops a computer's script and closes it, so one that is there after minutes has played without any. */
TEST(wc3_ai_master, the_script_plays_every_race) {
    FOR_LOOP(i, sizeof(omc_races) / sizeof(*omc_races)) {
        bot_t *bot = omc_begin(omc_races + i, WC3_AI_DIFFICULTY_MASTER);
        capt_run(10000);
        T_NOT_NULL(bot->vm);
        T_NOT_NULL(bot->hero_levels);
        T_EQ(ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].units), 5); /* the Hero and the four soldiers */
        capt_run(180000);
        T_NOT_NULL(bot->vm);
        omc_end();
    }
}

/* A Master's losses are soon replaced. With one rule for both levels it set out minutes later, and an Insane one, which earns as much,
 * caught up. All ten units of this town weigh 2, together 20, and four Footmen 8: enough for a Master, which needs 1.25 * 8 + 6, and
 * too little for a Hard one, which needs 8 + 0.8 * 8 + 8. The script tells its allies what it sets out for. */
TEST(wc3_ai_master, a_master_attacks_sooner_than_a_hard_one) {
    for (uint32_t rank = WC3_AI_DIFFICULTY_HARD; rank <= WC3_AI_DIFFICULTY_MASTER; rank++) {
        bot_t *bot = omc_begin(omc_races, rank);
        FOR_LOOP(i, 2) omc_unit(CAPT_FOOT, CAPT_FOE, MAKE(vec2_t, OMC_TOWN, 200.0f + 64.0f * i));
        capt_run(20000);
        T_NOT_NULL(bot->vm);
        T_EQ(G_BotGetAllianceTarget(&game.clients[CAPT_BOT].ps) != NULL, rank == WC3_AI_DIFFICULTY_MASTER);
        omc_end();
    }
}

/* With its last mine dry a computer will be no stronger, so it attacks an enemy it would have let be. An Undead one that outweighed its enemy
 * 79 to 52 at minute 23 waited for more to the end, at minute 40. Here it is 20 to 8 once more, too little for a Hard one with a mine. */
TEST(wc3_ai_master, a_town_whose_mine_is_dry_attacks_with_what_it_has) {
    static UnitAbilities_t const gold = { .abilList = "Agld" };
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_HARD);
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), -OMC_TOWN, 700);
    omc_dig_begin();
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->svflags |= SVF_MONSTER; /* a computer sees no other unit */
    mine->data.UnitAbilities = &gold;
    mine->resources = mine->health.value = mine->health.max_value = 1000;
    FOR_LOOP(i, 2) omc_unit(CAPT_FOOT, CAPT_FOE, MAKE(vec2_t, OMC_TOWN, 200.0f + 64.0f * i));
    capt_run(20000);
    T_NULL(G_BotGetAllianceTarget(&game.clients[CAPT_BOT].ps));
    G_FreeEdict(mine);
    capt_run(5000);
    T_NOT_NULL(bot->vm);
    T_NOT_NULL(G_BotGetAllianceTarget(&game.clients[CAPT_BOT].ps));
    omc_end();
    omc_dig_end();
}

/* The captain waits for those he leads. The script waited as well, for whoever had not come along, and some never do: an Undead army of 100
 * food went to and fro in its town for the Ghouls at its trees from minute 28 to 38 of a game, against an enemy of 10 food. Here four workers
 * in a corner, nearly half of what this town weighs, stay there. */
TEST(wc3_ai_master, an_attack_does_not_wait_for_those_who_stay_at_home) {
    static uint8_t const open[OMC_WIDE * OMC_WIDE];
    float const half = OMC_WIDE * 16.0f, far = 3500;
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_MASTER);
    botCaptain_t const *captain = bot->captains + BOT_CAPTAIN_ATTACK;
    uint32_t left = 0;
    CM_SetupTestPathmap(OMC_WIDE, OMC_WIDE, open); /* within 2500 of the enemy's hall it waited for nobody */
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -half, -half }, .max = { half, half }));
    FILTER_EDICTS(it, it->inuse && it->s.player == CAPT_FOE) capt_put(it, far, it->s.origin2.y);
    capt_run(2500);
    T_NOT_NULL(captain->target);
    FILTER_EDICTS(it, it->inuse && it->class_id == omc_races[0].worker) {
        if (left++ < 4) capt_put(it, -1900, 1900);
        else G_FreeEdict(it);
    }
    capt_run(20000);
    T_NOT_NULL(bot->vm);
    T_ASSERT(captain->at.x > far - 1000);
    omc_end();
}

/* Allied computers meet before they attack together, at the hall nearest to the enemy. One whose army was at a creep camp when an ally named
 * the enemy came with those it had there, and whoever had been trained since stayed at home: 22 of a Night Elf's 50 food met its ally. Here
 * the enemy's 26 are too many for its nine, who weigh 18, and not for them and the ally's 10. They wait beside the ally's hall for his five.
 * Its captain turned home from there again and again, because a point with nobody to fight does not hold him, and a unit that lives does. */
TEST(wc3_ai_master, everybody_comes_to_the_alliances_gathering) {
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_MASTER);
    botCaptain_t const *captain = bot->captains + BOT_CAPTAIN_ATTACK;
    player_t *us = &game.clients[CAPT_BOT].ps, *ally = &game.clients[OMC_ALLY].ps;
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    edict_t *creep = omc_unit(MAKEFOURCC('n','g','n','o'), PLAYER_NEUTRAL_AGGRESSIVE, MAKE(vec2_t, -1700, 1700)), *target = NULL;
    edict_t *meet = omc_hall(omc_races[0].hall, OMC_ALLY, 0), *hero = NULL;
    vec2_t at;
    capt_put(meet, 0, -1700);
    creep->health.value = creep->health.max_value = CAPT_LASTS;
    G_CreepGuardInit(creep);
    info->players[OMC_ALLY].playerType = kPlayerTypeComputer;
    game.clients[OMC_ALLY].mapplayer = info->players + OMC_ALLY;
    game.clients[OMC_ALLY].jass.controller = MAP_CONTROL_COMPUTER;
    G_SetPlayerAlliance(us, ally, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally, us, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, ally, ALLIANCE_PASSIVE, false);
    FOR_LOOP(i, 5) omc_unit(CAPT_FOOT, OMC_ALLY, MAKE(vec2_t, -1900.0f + 32.0f * i, -1900)); /* too far off to be with the others */
    FOR_LOOP(i, 4) omc_unit(omc_races[0].soldier, CAPT_BOT, MAKE(vec2_t, -OMC_TOWN + 64.0f * i, -500));
    FOR_LOOP(i, 11) omc_unit(CAPT_FOOT, CAPT_FOE, MAKE(vec2_t, OMC_TOWN + 64.0f * i, 200));
    capt_run(15000);
    T_EQ(captain->target, creep);
    FOR_LOOP(i, 2) omc_unit(omc_races[0].soldier, CAPT_BOT, MAKE(vec2_t, -OMC_TOWN, -600.0f - 64.0f * i));
    FILTER_EDICTS(it, it->inuse && it->s.player == CAPT_FOE && (it->s.flags & EF_BUILDING)) target = it;
    FILTER_EDICTS(it, it->inuse && it->class_id == omc_races[0].hero) hero = it;
    G_BotSetAllianceTarget(ally, target);
    capt_run(5000);
    T_EQ(captain->target, meet);
    T_EQ(ARRAY_COUNT(captain->units), 11);
    T_Damage(creep, NULL, CAPT_LASTS);
    capt_run(25000);
    T_NOT_NULL(bot->vm);
    T_ASSERT(Vector2_distance(&captain->at, &meet->s.origin2) < 400);
    at = hero->s.origin2;
    capt_run(3000);
    T_ASSERT(Vector2_distance(&at, &hero->s.origin2) < 1);
    omc_end();
    game.clients[OMC_ALLY].jass.controller = MAP_CONTROL_USER;
}

static edict_t *omc_ghoul(float x) {
    static UnitAbilities_t const harvest = { .abilList = "Ahrl" };
    edict_t *unit = omc_unit(OMC_GHOUL, CAPT_BOT, MAKE(vec2_t, x, -500));
    unit->data.UnitAbilities = &harvest;
    return unit;
}

/* Another twenty Footmen for the enemy, more than the computer attacks: its army stays at home. */
static void omc_menace(void) {
    FOR_LOOP(i, 20) omc_unit(CAPT_FOOT, CAPT_FOE, MAKE(vec2_t, OMC_TOWN + 64.0f * (i % 10), 200.0f + 64.0f * (i / 10)));
}

/* HarvestWood finds the trees within 1200 of a town, and they come to an end. On Twisted Meadows an Undead computer had none left from minute
 * 19 on: 16 Ghouls stood in its town to the end of the game, with 152 trees up to 600 farther off, and without lumber for a new Haunted Gold
 * Mine it earned nothing any more. */
TEST(wc3_ai_master, a_crew_goes_on_to_farther_trees) {
    bot_t *bot = omc_begin(omc_races + 2, WC3_AI_DIFFICULTY_HARD);
    uint32_t cut = 0;
    omc_dig_begin();
    omc_menace();
    FOR_LOOP(i, 4) omc_ghoul(-OMC_TOWN + 64.0f * i);
    FOR_LOOP(i, 4) omc_tree(-OMC_TOWN + 128.0f * i, 1500);
    capt_run(20000);
    T_NOT_NULL(bot->vm);
    FILTER_EDICTS(it, it->inuse && it->class_id == OMC_GHOUL) cut += it->currentmove && it->currentmove->proc == CAbilityHarvest;
    T_EQ(cut, 3); /* the crew beside a hall of the first level */
    omc_end();
    omc_dig_end();
}

/* HarvestWood takes the newest Ghoul that does not cut, wherever it is. When one at the trees fell during an attack, the script called one of
 * its army back to them from the enemy's town. The army here is the Hero, four Crypt Fiends and five of eight Ghouls, and stays at home until
 * the other three are at work. A Ghoul trained during the attack takes the place of the one that fell. */
TEST(wc3_ai_master, an_attack_keeps_its_ghouls) {
    bot_t *bot = omc_begin(omc_races + 2, WC3_AI_DIFFICULTY_MASTER);
    botCaptain_t const *captain = bot->captains + BOT_CAPTAIN_ATTACK;
    edict_t *cutter = NULL, *fresh;
    omc_dig_begin();
    FOR_LOOP(i, 8) omc_ghoul(-OMC_TOWN + 64.0f * i);
    FOR_LOOP(i, 4) omc_tree(-OMC_TOWN - 400, 64.0f * i);
    omc_menace();
    capt_run(20000);
    T_NULL(captain->target);
    T_EQ(ARRAY_COUNT(captain->units), 10);
    FILTER_EDICTS(it, it->inuse && it->s.player == CAPT_FOE && it->s.origin2.y >= 200) G_FreeEdict(it);
    capt_run(5000);
    T_NOT_NULL(captain->target);
    T_EQ(ARRAY_COUNT(captain->units), 10);
    FILTER_EDICTS(it, it->inuse && it->class_id == OMC_GHOUL && !G_BotCaptainHasUnit(bot, it)) cutter = it;
    T_NOT_NULL(cutter);
    if (cutter) T_Damage(cutter, NULL, CAPT_LIFE);
    capt_run(3000);
    T_NOT_NULL(bot->vm);
    T_EQ(ARRAY_COUNT(captain->units), 10);
    fresh = omc_ghoul(-OMC_TOWN);
    capt_run(3000);
    T_EQ(ARRAY_COUNT(captain->units), 10);
    T_ASSERT(fresh->currentmove && fresh->currentmove->proc == CAbilityHarvest);
    omc_end();
    omc_dig_end();
}

/* The army waits while a Hero buys a scroll or a salve, but not for one who finds no way to the shop. Here the Arcane Vault stands 500
 * behind the edge of ground that nobody walks on. */
TEST(wc3_ai_master, a_hero_who_cannot_reach_the_shop_holds_nobody_up) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    static UnitAbilities_t const pack = { .abilList = "AInv" };
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_MASTER);
    slkTestData_t *six = parse_slk_string("C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n");
    slkTestData_t *stock = G_SetSLKRows("AbilityData", six);
    edict_t *hero = NULL;
    FILTER_EDICTS(it, it->inuse && it->class_id == omc_races[0].hero) hero = it;
    T_NOT_NULL(hero);
    hero->data.UnitBalance = G_UnitBalance(omc_races[0].hero); /* the captain's fixture made him a Footman, who carries nothing */
    hero->data.UnitAbilities = &pack;
    G_InitInventory(hero);
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, MAKE(box2_t, .min = { -OMC_TOWN - 500, 400 }, .max = { -OMC_TOWN + 500, 1400 }));
    capt_world(cells);
    omc_hall(MAKEFOURCC('h','v','l','t'), CAPT_BOT, -OMC_TOWN)->s.origin2 = MAKE(vec2_t, -OMC_TOWN, 900);
    capt_run(20000);
    T_NULL(G_BotGetAllianceTarget(&game.clients[CAPT_BOT].ps));
    capt_run(40000);
    T_NOT_NULL(bot->vm);
    T_NOT_NULL(G_BotGetAllianceTarget(&game.clients[CAPT_BOT].ps));
    omc_end();
    G_SetSLKRows("AbilityData", stock);
    free_slk_rows(six);
}

/* GetUnitGoldCost and GetUnitWoodCost name a dead Hero's whole price, 425 and 100, but his revival costs a part of the gold and no
 * lumber. The script waited for that lumber: a Night Elf's army was gone from minute 14 to 19 of a game with 4156 gold. */
TEST(wc3_ai_master, a_dead_hero_comes_back_without_lumber) {
    stbIniCache_t const misc = game.config.misc;
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_MASTER);
    player_t *player = &game.clients[CAPT_BOT].ps;
    edict_t *altar = omc_hall(MAKEFOURCC('h','a','l','t'), CAPT_BOT, -OMC_TOWN - 400), *hero = NULL;
    game.config.misc = (stbIniCache_t){ 0 };
    Stb_IniCacheLoadBuffer(&game.config.misc, omc_misc);
    game.clients[CAPT_BOT].jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    altar->data.UnitProfile = &omc_altar;
    FILTER_EDICTS(it, it->inuse && it->class_id == omc_races[0].hero) hero = it;
    T_NOT_NULL(hero);
    capt_run(5000);
    hero->data.UnitBalance = G_UnitBalance(omc_races[0].hero); /* the captain's fixture made him a Footman, who does not come back */
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    hero->wait = (float)FRAMETIME / 1000.0f; /* one step, whatever DissipateTime the archive has */
    unit_decay_think(hero);
    T_ASSERT(G_HeroAwaitsRevival(hero));
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 4000;
    player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    capt_run(5000);
    T_NOT_NULL(bot->vm);
    T_ASSERT(G_HeroIsReviving(hero));
    omc_end();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = misc;
}

/* Its clock, its groups and what it remembers of each unit travel with a saved game. */
TEST(wc3_ai_master, the_script_goes_on_after_a_load) {
    cstring_t const file = Test_TempPath("ai-master.bin");
    bot_t *bot = omc_begin(omc_races, WC3_AI_DIFFICULTY_MASTER);
    capt_run(30000);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(ReadGame(file));
    remove(file);
    T_NOT_NULL(bot->vm);
    T_EQ(game.clients[CAPT_BOT].jass.ai_difficulty, WC3_AI_DIFFICULTY_MASTER);
    capt_run(60000);
    T_NOT_NULL(bot->vm);
    omc_end();
}
#endif
