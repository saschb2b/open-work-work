#ifdef BZ_TESTS
/* Hard and Master, the two computer levels that 1.29.2 does not have (#2139): which script plays them, what the income and
 * the other scripts see of them, and Open Work Work's own script at play (docs/games/warcraft-3/master-computer.md). */
#include "t_captain_fixture.h"
#include "ai/bot_master.h"
#include "common/mpq.h"
#include "core/map_control.h"
#include "games/warcraft-3/common/difficulty.h"
#include "units/income.h"

#define OMC_ERRORS 8 // errors; how many of the script's the failing test prints
#define OMC_TOWN 1200.0f // distance; the computer's town west of the middle and its enemy's east of it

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
    hall->health.value = hall->health.max_value = 1500;
    return hall;
}

/* A town of the race with a Hero and four soldiers, and an enemy who has a hall and two Footmen. */
static bot_t *omc_begin(omcRace_t const *it) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    capt_world(NULL);
    info = (mapInfo_t *)level.mapinfo;
    level.time = 1000;
    info->players[CAPT_BOT].playerType = kPlayerTypeComputer;
    info->players[CAPT_FOE].playerType = kPlayerTypeHuman;
    game.clients[CAPT_BOT].mapplayer = info->players + CAPT_BOT;
    game.clients[CAPT_FOE].mapplayer = info->players + CAPT_FOE;
    game.clients[CAPT_BOT].jass.ai_difficulty = WC3_AI_DIFFICULTY_MASTER;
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

/* An error stops a computer's script and closes it, so one that is there after minutes has played without any. */
TEST(wc3_ai_master, the_script_plays_every_race) {
    static omcRace_t const races[] = {
        { kPlayerRaceHuman, MAKEFOURCC('h','t','o','w'), MAKEFOURCC('h','p','e','a'), MAKEFOURCC('H','a','m','g'), MAKEFOURCC('h','f','o','o') },
        { kPlayerRaceOrc, MAKEFOURCC('o','g','r','e'), MAKEFOURCC('o','p','e','o'), MAKEFOURCC('O','f','a','r'), MAKEFOURCC('o','g','r','u') },
        { kPlayerRaceUndead, MAKEFOURCC('u','n','p','l'), MAKEFOURCC('u','a','c','o'), MAKEFOURCC('U','d','e','a'), MAKEFOURCC('u','c','r','y') },
        { kPlayerRaceNightElf, MAKEFOURCC('e','t','o','l'), MAKEFOURCC('e','w','s','p'), MAKEFOURCC('E','d','e','m'), MAKEFOURCC('e','a','r','c') },
    };
    FOR_LOOP(i, sizeof(races) / sizeof(*races)) {
        bot_t *bot = omc_begin(races + i);
        capt_run(10000);
        T_NOT_NULL(bot->vm);
        T_NOT_NULL(bot->hero_levels);
        T_EQ(ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].units), 5); /* the Hero and the four soldiers */
        capt_run(180000);
        T_NOT_NULL(bot->vm);
        G_BotStop(CAPT_BOT);
    }
    reset_entities();
}

/* Its clock, its groups and what it remembers of each unit travel with a saved game. */
TEST(wc3_ai_master, the_script_goes_on_after_a_load) {
    static omcRace_t const human = {
        kPlayerRaceHuman, MAKEFOURCC('h','t','o','w'), MAKEFOURCC('h','p','e','a'), MAKEFOURCC('H','a','m','g'), MAKEFOURCC('h','f','o','o')
    };
    cstring_t const file = Test_TempPath("ai-master.bin");
    bot_t *bot = omc_begin(&human);
    capt_run(30000);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(ReadGame(file));
    remove(file);
    T_NOT_NULL(bot->vm);
    T_EQ(game.clients[CAPT_BOT].jass.ai_difficulty, WC3_AI_DIFFICULTY_MASTER);
    capt_run(60000);
    T_NOT_NULL(bot->vm);
    G_BotStop(CAPT_BOT);
    reset_entities();
}
#endif
