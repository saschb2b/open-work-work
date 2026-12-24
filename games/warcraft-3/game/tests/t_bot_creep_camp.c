#ifdef BZ_TESTS

/* Which creep camp GetCreepCamp gives a computer's script (#2139), as 1.29.2 answers it on Plunder Isle, measured with
 * tools/parity/probes/ai-creep-camps.j (docs/games/warcraft-3/player-ai-creep-camps.md). Ours gave the camp nearest to
 * the main hall as the crow flies. Where nobody can walk to that one, the army sent at it stood in front for good. */
#include "t_captain_fixture.h"
#include "../ai/bot_enemy.h"

enum {
    BCC_GNOLL = MAKEFOURCC('n','g','n','o'), // of level 1
    BCC_BRUTE = MAKEFOURCC('n','g','n','b'), // 3
    BCC_OGRE = MAKEFOURCC('n','o','g','l'), // 7
    BCC_HARPY = MAKEFOURCC('n','h','r','w'), // 3, and flies
    BCC_HUT = MAKEFOURCC('n','g','n','h'), // a building
    BCC_LONG = 512, // path cells; the length of the strip, 16384 units
    BCC_BASE = -8000, // world x of the captain on the strip
    BCC_BEHIND = 6400, // units behind a camp that will not do in which another one may; 200 path cells
};

static const char bcc_balance_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"level\"\nC;X3;K\"isbldg\"\n"
    "C;X1;Y2;K\"ngno\"\nC;X2;K1\n"
    "C;X1;Y3;K\"ngnb\"\nC;X2;K3\n"
    "C;X1;Y4;K\"nogl\"\nC;X2;K7\n"
    "C;X1;Y5;K\"nhrw\"\nC;X2;K3\n"
    "C;X1;Y6;K\"ngnh\"\nC;X3;K1\nE\n";
static slkTestData_t *bcc_rows, *bcc_old;

static edict_t *bcc_creep(uint32_t id, float x, float y) {
    edict_t *creep = alloc_test_unit(id, x, y);
    creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    creep->health.value = creep->health.max_value = 100;
    creep->svflags |= SVF_MONSTER;
    if (id == BCC_HUT) creep->runtime.flags |= UNIT_BALANCE_BUILDING;
    if (id == BCC_HARPY) creep->aiflags |= AI_FLYING;
    creep->stand = unit_stand;
    creep->die = unit_die;
    gi.LinkEntity(creep);
    G_CreepGuardInit(creep);
    return creep;
}

static edict_t *bcc_at(uint32_t id, float x) { return bcc_creep(id, x, 0); }

static void bcc_kill(edict_t *creep) {
    G_SetHealth(creep, 0);
    creep->die(creep, NULL);
}

/* The computer with its captains, the attack captain at (CAPT_BASE, 0) of an open world of 4096 units a side. */
static player_t *bcc_begin(void) {
    bcc_rows = parse_slk_string(bcc_balance_slk);
    bcc_old = G_SetSLKRows("UnitBalance", bcc_rows);
    return capt_camp(0);
}

/* The same on a strip of ground four path cells wide, where a way is as long as it is straight. */
static player_t *bcc_strip(void) {
    static uint8_t const open[BCC_LONG * 4];
    player_t *player = bcc_begin();
    CM_SetupTestPathmap(BCC_LONG, 4, open);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-BCC_LONG * 16.0f, -64}, .max = {BCC_LONG * 16.0f, 64}));
    G_BotSetCaptainHome(player, 1, BCC_BASE, 0);
    G_BotTeleportCaptain(player, BCC_BASE, 0);
    return player;
}

static void bcc_end(void) {
    G_BotStop(CAPT_BOT);
    reset_entities();
    G_SetSLKRows("UnitBalance", bcc_old);
    free_slk_rows(bcc_rows);
}

static edict_t *bcc_ask(int32_t least, int32_t most) { return G_BotGetCreepCamp(&game.clients[CAPT_BOT].ps, least, most, false); }
static edict_t *bcc_ask_flyers(int32_t least, int32_t most) { return G_BotGetCreepCamp(&game.clients[CAPT_BOT].ps, least, most, true); }

TEST(wc3_bot_creep_camp, a_script_without_captains_gets_none) {
    bcc_begin();
    edict_t *gnoll = bcc_at(BCC_GNOLL, -400);
    level.bots[CAPT_BOT].threat.captains = false;
    T_NULL(bcc_ask(0, 9));
    level.bots[CAPT_BOT].threat.captains = true;
    T_EQ(bcc_ask(0, 9), gnoll);
    T_NULL(G_BotGetCreepCamp(&game.clients[CAPT_FOE].ps, 0, 9, false)); /* a player without a script */
    bcc_end();
}

/* A wall from the south of the world almost to its north puts the one behind it farther than the one in the south. */
TEST(wc3_bot_creep_camp, the_nearest_is_measured_on_foot_from_the_attack_captain) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    bcc_begin();
    edict_t *behind = bcc_at(BCC_GNOLL, -300), *south = bcc_creep(BCC_GNOLL, -1200, -1700);
    T_EQ(bcc_ask(0, 9), behind);
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, MAKE(box2_t, .min = {-704, -2048}, .max = {-640, 1536}));
    capt_world(cells);
    T_EQ(bcc_ask(0, 9), south);
    level.bots[CAPT_BOT].captains[BOT_CAPTAIN_ATTACK].at = MAKE(vec2_t, 0, 0); /* wherever its halls are */
    T_EQ(bcc_ask(0, 9), behind);
    bcc_end();
}

TEST(wc3_bot_creep_camp, one_nobody_can_walk_to_is_no_answer) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    bcc_begin();
    edict_t *fenced = bcc_at(BCC_GNOLL, -300), *far = bcc_at(BCC_GNOLL, 1700);
    T_EQ(bcc_ask(0, 9), fenced);
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, MAKE(box2_t, .min = {-512, -256}, .max = {-448, 256}));
    capt_wall(cells, MAKE(box2_t, .min = {-128, -256}, .max = {-64, 256}));
    capt_wall(cells, MAKE(box2_t, .min = {-512, -256}, .max = {-64, -192}));
    capt_wall(cells, MAKE(box2_t, .min = {-512, 192}, .max = {-64, 256}));
    capt_world(cells);
    T_EQ(bcc_ask(0, 9), far);
    G_FreeEdict(far);
    T_NULL(bcc_ask(0, 9));
    bcc_end();
}

/* The strength is all levels of a camp together. */
TEST(wc3_bot_creep_camp, a_weaker_one_is_the_answer_where_none_is_strong_enough) {
    bcc_begin();
    edict_t *gnoll = bcc_at(BCC_GNOLL, -400), *brute = bcc_at(BCC_BRUTE, 600), *third = bcc_at(BCC_BRUTE, 1700);
    T_EQ(bcc_ask(0, 9), gnoll);
    T_EQ(bcc_ask(3, 9), brute);
    T_EQ(bcc_ask(4, 9), gnoll);
    bcc_at(BCC_GNOLL, 1800); /* the third camp is of level 4 now */
    T_EQ(bcc_ask(4, 9), third);
    T_EQ(bcc_ask(9, 1), gnoll);
    bcc_end();
}

/* 1.29.2's army does not walk past a camp it was not to take: those 200 path cells and more behind it are out. */
TEST(wc3_bot_creep_camp, one_too_strong_bars_those_far_behind_it) {
    bcc_strip();
    edict_t *gnoll = bcc_at(BCC_GNOLL, -7000 + BCC_BEHIND), *ogre = bcc_at(BCC_OGRE, -7000);
    T_EQ(bcc_ask(0, 9), ogre);
    T_EQ(bcc_ask(0, 6), gnoll);
    T_EQ(bcc_ask(2, 6), gnoll);
    gnoll->s.origin2.x += 32;
    T_NULL(bcc_ask(0, 6));
    T_NULL(bcc_ask(2, 6));
    G_FreeEdict(ogre);
    T_EQ(bcc_ask(0, 6), gnoll);
    /* In whatever order they were made. */
    ogre = bcc_at(BCC_OGRE, -7000);
    T_NULL(bcc_ask(0, 6));
    G_FreeEdict(gnoll);
    gnoll = bcc_at(BCC_GNOLL, -7000 + BCC_BEHIND + 32);
    T_NULL(bcc_ask(0, 6));
    bcc_end();
}

TEST(wc3_bot_creep_camp, a_flyer_counts_twice_and_bars_the_way_of_who_cannot_take_it) {
    bcc_strip();
    edict_t *harpy = bcc_at(BCC_HARPY, -7000), *gnoll = bcc_at(BCC_GNOLL, -7000 + BCC_BEHIND + 32);
    T_NULL(bcc_ask_flyers(0, 5));
    T_EQ(bcc_ask_flyers(0, 6), harpy);
    T_EQ(bcc_ask_flyers(6, 6), harpy);
    T_NULL(bcc_ask(0, 9));
    gnoll->s.origin2.x -= 32;
    T_EQ(bcc_ask(0, 9), gnoll);
    harpy->aiflags &= ~AI_FLYING; /* caught in a net, it stands on the ground */
    T_EQ(bcc_ask(3, 3), harpy);
    bcc_end();
}

/* Not the nearest of its creeps: the one it was begun with, then the next, and whoever takes a dead one's place. */
TEST(wc3_bot_creep_camp, the_first_living_creep_stands_for_its_camp) {
    bcc_begin();
    edict_t *first = bcc_at(BCC_GNOLL, 300), *second = bcc_at(BCC_GNOLL, 0);
    T_EQ(bcc_ask(2, 2), first);
    bcc_kill(first);
    T_EQ(bcc_ask(0, 9), second);
    edict_t *third = bcc_at(BCC_GNOLL, 300);
    T_EQ(bcc_ask(2, 2), third);
    G_FreeEdict(third);
    T_EQ(bcc_ask(1, 1), second);
    bcc_end();
}

TEST(wc3_bot_creep_camp, one_the_player_cannot_see_is_left_out) {
    bcc_begin();
    edict_t *near = bcc_at(BCC_GNOLL, -400), *far = bcc_at(BCC_GNOLL, 1700);
    near->s.renderfx |= RF_HIDDEN; /* ShowUnit(false) hides nothing from the question */
    T_EQ(bcc_ask(0, 9), near);
    near->s.renderfx &= ~RF_HIDDEN;
    G_SetUnitFlag(near, UNIT_FLAG_INVULNERABLE, true);
    T_EQ(bcc_ask(0, 9), near);
    near->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    T_EQ(bcc_ask(0, 9), far);
    bcc_at(BCC_GNOLL, -300); /* a visible one beside it */
    T_EQ(bcc_ask(2, 2), near);
    bcc_end();
}

/* It has no level, but leads the camp of those round it like any other. */
TEST(wc3_bot_creep_camp, a_building_of_the_creeps_is_one_of_a_camp) {
    bcc_begin();
    edict_t *far = bcc_at(BCC_GNOLL, 1900), *hut = bcc_at(BCC_HUT, 200);
    T_EQ(bcc_ask(0, 9), hut);
    T_EQ(bcc_ask(1, 9), far);
    edict_t *east = bcc_at(BCC_GNOLL, 900);
    bcc_at(BCC_GNOLL, -500);
    T_EQ(bcc_ask(2, 2), hut);
    bcc_kill(hut);
    T_EQ(bcc_ask(2, 2), east);
    bcc_end();
}

TEST(wc3_bot_creep_camp, one_given_to_a_player_is_in_none) {
    bcc_begin();
    edict_t *far = bcc_at(BCC_GNOLL, 1700), *near = bcc_at(BCC_GNOLL, 300);
    T_EQ(bcc_ask(0, 9), near);
    G_SetUnitPlayer(near, CAPT_FOE);
    T_EQ(bcc_ask(0, 9), far);
    G_SetUnitPlayer(near, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bcc_ask(0, 9), near);
    bcc_end();
}

TEST(wc3_bot_creep_camp, a_ward_and_a_summoned_unit_are_in_none) {
    bcc_begin();
    edict_t *gnoll = bcc_at(BCC_GNOLL, 1700), *ward = alloc_test_unit(BCC_BRUTE, -400, 0);
    ward->health.value = ward->health.max_value = 100;
    ward->targtype = TARG_WARD;
    G_SetUnitPlayer(ward, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bcc_ask(0, 9), gnoll);
    G_SetUnitPlayer(ward, CAPT_FOE);
    ward->targtype = TARG_GROUND;
    ward->script_unit_types = 1u << WC3_UNIT_TYPE_SUMMONED;
    G_SetUnitPlayer(ward, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bcc_ask(0, 9), gnoll);
    ward->script_unit_types = 0;
    G_SetUnitPlayer(ward, CAPT_FOE);
    G_SetUnitPlayer(ward, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bcc_ask(0, 9), ward);
    bcc_end();
}

TEST(wc3_bot_creep_camp, a_camp_holds_twelve) {
    edict_t *creeps[14];
    bcc_begin();
    FOR_LOOP(i, 12) creeps[i] = bcc_creep(BCC_GNOLL, 64.0f * (i / 2), 64.0f * (i % 2));
    T_EQ(bcc_ask(12, 12), creeps[0]);
    T_NULL(bcc_ask(0, 11));
    creeps[12] = bcc_at(BCC_GNOLL, 384);
    T_EQ(bcc_ask(12, 99), creeps[0]);
    T_EQ(bcc_ask(0, 1), creeps[12]);
    creeps[13] = bcc_at(BCC_GNOLL, 448);
    T_EQ(bcc_ask(2, 2), creeps[12]);
    /* A death makes room again. */
    bcc_kill(creeps[5]);
    T_EQ(bcc_ask(11, 11), creeps[0]);
    bcc_at(BCC_GNOLL, -64);
    T_EQ(bcc_ask(3, 11), creeps[12]);
    T_EQ(bcc_ask(12, 12), creeps[0]);
    bcc_end();
}

#endif
