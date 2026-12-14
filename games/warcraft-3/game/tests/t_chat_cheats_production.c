#ifdef BZ_TESTS
/*
 * t_chat_cheats_production.c — the warpten, pointbreak and synergy chat cheats (issue #623), as 1.29.2 measured them
 * (docs/games/warcraft-3/chat-cheats.md): warpten makes training, construction, research and building upgrades 16
 * times faster, pointbreak lets training go past the food cap, synergy lifts a unit's or building's requirements.
 * Each is a toggle: typed again, it is off.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void ai_train_build(edict_t *ent);

#define CP_HALL MAKEFOURCC('h','t','o','w')
#define CP_KEEP MAKEFOURCC('h','k','e','e')
#define CP_KNIGHT MAKEFOURCC('h','0','k','n') // the fixture's unit that requires a Castle
#define CP_BARRACKS MAKEFOURCC('h','0','b','r') // a building that trains it
#define CP_KEEP_FRAMES 88 // frames; the Keep's 140 s over 16 is 8.75 s, done on the 88th 0.1 s frame

/* UnitBalance.slk's Town Hall and Keep: costs, hit points and build time as 1.29.2 authors them. */
static const char cp_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\nE\n";

static void cp_say(cstring_t text) { G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text }); }

static gameClient_t *cp_begin(void) {
    gameClient_t *client = &game.clients[0];
    reset_entities(); setup_test_world();
    client->chat_cheats = 0;
    memset(client->tech, 0, sizeof(client->tech));
    T_ASSERT(G_IsSinglePlayer());
    return client;
}

static void cp_end(void) {
    game.clients[0].chat_cheats = 0;
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    reset_entities(); setup_test_world();
}

/* A Barracks of player 0 training a 20 s unit of 100 hit points, the head of its queue. */
static edict_t *cp_trainee(edict_t **producer, UnitBalance_t *balance) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    *producer = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0.0f, 0.0f);
    (*producer)->s.player = unit->s.player = game.clients[0].ps.number;
    (*producer)->build = unit;
    G_SetUnitFlag(unit, UNIT_FLAG_TRAINING, true);
    *balance = (UnitBalance_t){ .buildTime = 20, .foodUsed = 2 };
    unit->data.UnitBalance = balance;
    unit->health.max_value = 100.0f;
    unit->health.value = 0.0f;
    return unit;
}

/* warpten: a 20 s unit gains 16 times the hit points a frame, 8 of its 100 in place of 0.5. */
TEST(wc3_chat_cheats_production, warpten_trains_sixteen_times_faster) {
    gameClient_t *client = cp_begin();
    UnitBalance_t balance;
    edict_t *producer, *unit = cp_trainee(&producer, &balance);
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 10;
    level.time += FRAMETIME; /* each call is a later tick: a trainee gains nothing in the frame it was queued */
    ai_train_build(producer);
    T_FEQ(unit->health.value, 0.5f, 0.001f);
    cp_say("warpten");
    level.time += FRAMETIME;
    ai_train_build(producer);
    T_FEQ(unit->health.value, 8.5f, 0.001f);
    cp_say("warpten");
    level.time += FRAMETIME;
    ai_train_build(producer);
    T_FEQ(unit->health.value, 9.0f, 0.001f);
    cp_end();
}

/* warpten: the Keep's 140 s upgrade is done in 8.75 s. */
TEST(wc3_chat_cheats_production, warpten_upgrades_a_keep_in_under_nine_seconds) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    slkTestData_t *rows = parse_slk_string(cp_balance_slk), *old;
    gameClient_t *client = cp_begin();
    edict_t *hall;
    old = G_SetSLKRows("UnitBalance", rows);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    hall = alloc_test_unit(CP_HALL, 0, 0);
    hall->data.UnitProfile = &profile;
    hall->s.player = client->ps.number;
    T_ASSERT(G_StartBuildingUpgrade(hall, CP_KEEP));
    cp_say("warpten");
    /* The upgrade gains its first step on the tick after it began (#1720), as the frame loop advances time. */
    FOR_LOOP(i, CP_KEEP_FRAMES - 1) level.time += FRAMETIME, G_RunBuildingUpgradeFrame(hall);
    T_ASSERT(G_BuildingUpgradeActive(hall));
    level.time += FRAMETIME;
    G_RunBuildingUpgradeFrame(hall);
    T_ASSERT(!G_BuildingUpgradeActive(hall));
    T_EQ(hall->class_id, CP_KEEP);
    cp_end();
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
}

/* pointbreak: at 7 food used of a cap of 0 a 2-food unit trains and its food is counted; off, it waits again. */
TEST(wc3_chat_cheats_production, pointbreak_trains_past_the_food_cap) {
    gameClient_t *client = cp_begin();
    UnitBalance_t balance;
    edict_t *producer, *unit = cp_trainee(&producer, &balance);
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 7;
    T_ASSERT(!G_PlayerHasFoodFor(client, 2));
    cp_say("pointbreak");
    T_ASSERT(G_PlayerHasFoodFor(client, 2));
    level.time += FRAMETIME; /* a later tick than the queue's */
    ai_train_build(producer);
    T_ASSERT(unit->health.value > 0.0f);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], 9);
    cp_say("pointbreak");
    T_ASSERT(!G_PlayerHasFoodFor(client, 2));
    cp_end();
}

/* synergy: a unit that requires a Castle the player lacks can be trained; off, it is disabled again. */
TEST(wc3_chat_cheats_production, synergy_lifts_requirements) {
    mapInfo_t mapinfo, *saved;
    unitModification_t knight_mods[1], barracks_mods[1];
    unitData_t custom[2];
    gameClient_t *client = cp_begin();
    edict_t *barracks;
    knight_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','r','e','q'), .type = mod_string, .data = "hcas");
    barracks_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "h0kn");
    custom[0] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = CP_KNIGHT, .numbeOfModifications = 1, .modifications = knight_mods);
    custom[1] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = CP_BARRACKS, .numbeOfModifications = 1, .modifications = barracks_mods);
    saved = (mapInfo_t *)level.mapinfo;
    mapinfo = MAKE(mapInfo_t, .num_userCreatedUnits = 2, .userCreatedUnits = custom);
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;
    barracks = alloc_test_unit(CP_BARRACKS, 256, 192);
    barracks->s.player = client->ps.number;
    T_EQ(G_GetTrainCommandState(client, barracks, CP_KNIGHT, NULL, 0), BUILD_COMMAND_DISABLED);
    cp_say("synergy");
    T_EQ(G_GetTrainCommandState(client, barracks, CP_KNIGHT, NULL, 0), BUILD_COMMAND_AVAILABLE);
    cp_say("synergy");
    T_EQ(G_GetTrainCommandState(client, barracks, CP_KNIGHT, NULL, 0), BUILD_COMMAND_DISABLED);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    cp_end();
}

#endif
