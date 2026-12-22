#ifdef BZ_TESTS

/* What a computer's script is told of its enemies (#2139), as 1.29.2 answers it on Plunder Isle, measured with
 * tools/parity/probes/ai-enemy-targets.j (docs/games/warcraft-3/player-ai-enemy-targets.md). Ours knew of halls alone:
 * once an enemy's last one was gone GetEnemyBase was null, and the winner's army stayed at home for good. */
#include "t_captain_fixture.h"
#include "../ai/bot_enemy.h"

enum {
    BEN_HALL = MAKEFOURCC('h','t','o','w'),
    BEN_FARM = MAKEFOURCC('h','h','o','u'),
    BEN_TOWER = MAKEFOURCC('h','g','t','w'),
    BEN_MINE = MAKEFOURCC('n','g','o','l'),
    BEN_PEASANT = MAKEFOURCC('h','p','e','a'),
    BEN_PALADIN = MAKEFOURCC('H','p','a','l'),
    BEN_THIRD = 3, // player slot; one more enemy, at peace with CAPT_FOE, or an ally
    BEN_HOME = -1600, // world x of the computer's Town Hall, which stands on the x axis
    BEN_LONG = 100, // frames; a tenth of a second each, more than any search here takes
    BEN_LOOK = 10000, // ms between two looks for a mega target
};

/* 1.29.2's rows cut to what the answers read: who is a building, a town hall or a worker, and everyone's level. */
static const char ben_balance_slk[] =
    "ID;PWXL;N;E\nB;X4;Y8;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"level\"\nC;X3;K\"isbldg\"\nC;X4;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X3;K1\nC;X4;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X3;K1\nC;X4;K\"Mechanical\"\n"
    "C;X1;Y4;K\"hgtw\"\nC;X2;K1\nC;X3;K1\nC;X4;K\"Mechanical\"\n"
    "C;X1;Y5;K\"hfoo\"\nC;X2;K2\n"
    "C;X1;Y6;K\"hpea\"\nC;X2;K1\nC;X4;K\"Peon\"\n"
    "C;X1;Y7;K\"Hpal\"\nC;X2;K5\n"
    "C;X1;Y8;K\"ngol\"\nC;X3;K1\nE\n";
static UnitAbilities_t const ben_mine_abilities = { .abilList = "Agld" };
static slkTestData_t *ben_rows, *ben_old;

/* Anything but a Footman, who comes from capt_unit: it stands where it is. */
static edict_t *ben_unit(uint32_t id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(id, x, y);
    unit->s.player = player;
    if (!G_UnitIsStructure(unit)) unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = CAPT_LIFE;
    unit->stand = unit_stand;
    if (id == BEN_TOWER) unit->unit_state->attack1.type = ATK_PIERCE;
    if (id == BEN_PALADIN) unit->unit_state->hero.level = 1;
    gi.LinkEntity(unit);
    return unit;
}

static edict_t *ben_mine(float x, float y, int32_t gold) {
    edict_t *mine = ben_unit(BEN_MINE, x, y, PLAYER_NEUTRAL_PASSIVE);
    mine->data.UnitAbilities = &ben_mine_abilities;
    mine->resources = gold;
    G_SetUnitFlag(mine, UNIT_FLAG_INVULNERABLE, true); /* as the game makes every Gold Mine */
    return mine;
}

/* The computer with its captains and its Town Hall in an open world of 4096 units a side, and nobody else there. */
static player_t *ben_begin(void) {
    ben_rows = parse_slk_string(ben_balance_slk);
    ben_old = G_SetSLKRows("UnitBalance", ben_rows);
    player_t *player = capt_camp(0), *foe = &game.clients[CAPT_FOE].ps, *third = &game.clients[BEN_THIRD].ps;
    third->number = BEN_THIRD;
    G_SetPlayerAlliance(foe, third, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(third, foe, ALLIANCE_PASSIVE, true);
    ben_unit(BEN_HALL, BEN_HOME, 0, CAPT_BOT);
    return player;
}

static void ben_end(void) {
    G_BotStop(CAPT_BOT);
    reset_entities();
    G_SetSLKRows("UnitBalance", ben_old);
    free_slk_rows(ben_rows);
}

/* GetEnemyBase as common.ai asks for it: StartGetEnemyBase, and then once WaitGetEnemyBase says no more. */
static edict_t *ben_base(player_t *player) {
    G_BotStartGetEnemyBase(player);
    FOR_LOOP(i, BEN_LONG) if (G_BotWaitGetEnemyBase(player)) capt_frame();
    T_ASSERT(!G_BotWaitGetEnemyBase(player));
    return G_BotGetEnemyBase(player);
}

/* Ground nobody walks on, in world units. */
static void ben_wall(uint8_t *cells, box2_t box) {
    int32_t const mid = CAPT_CELLS / 2;
    for (int32_t y = mid + (int32_t)box.min.y / 32; y < mid + (int32_t)box.max.y / 32; y++)
        for (int32_t x = mid + (int32_t)box.min.x / 32; x < mid + (int32_t)box.max.x / 32; x++)
            cells[y * CAPT_CELLS + x] = CM_PATHING_UNWALKABLE;
}

TEST(wc3_bot_enemy, base_is_the_nearest_unit_whatever_it_is) {
    player_t *player = ben_begin();
    edict_t *hall = ben_unit(BEN_HALL, 1700, 0, CAPT_FOE), *farm = ben_unit(BEN_FARM, 900, 0, BEN_THIRD);
    edict_t *foot = capt_unit(0, 0, CAPT_FOE);
    T_NULL(G_BotGetEnemyBase(player)); /* nobody asked yet */
    T_EQ(ben_base(player), foot);
    G_SetHealth(foot, 0);
    T_NULL(G_BotGetEnemyBase(player)); /* a dead one is no answer */
    T_EQ(ben_base(player), farm);
    G_FreeEdict(farm);
    T_EQ(ben_base(player), hall);
    G_FreeEdict(hall);
    T_NULL(ben_base(player));
    ben_end();
}

/* From each of the computer's halls, and from its halls alone. */
TEST(wc3_bot_enemy, base_is_the_one_nearest_to_any_hall_of_the_computer) {
    player_t *player = ben_begin();
    edict_t *middle = capt_unit(-200, 0, CAPT_FOE), *corner = capt_unit(1700, 1000, CAPT_FOE);
    T_EQ(ben_base(player), middle);
    edict_t *second = ben_unit(BEN_HALL, 1700, 1900, CAPT_BOT);
    T_EQ(ben_base(player), corner);
    second->class_id = BEN_FARM;
    G_BindEntityData(second);
    T_EQ(ben_base(player), middle);
    FILTER_EDICTS(hall, hall->class_id == BEN_HALL && hall->s.player == CAPT_BOT) G_FreeEdict(hall);
    T_NULL(ben_base(player));
    ben_end();
}

/* Footmen Frenzy's bases are a barracks the map marks "mechanical,townhall" with no Return Resources ability, and its
 * World Editor AI scripts attack GetEnemyBase. Towns were gold drop-offs once, and those computers never attacked. */
TEST(wc3_bot_enemy, base_is_looked_for_from_any_building_the_map_calls_a_town_hall) {
    static UnitBalance_t const marked = { .type = "mechanical,townhall", .isBuilding = true };
    player_t *player = ben_begin();
    edict_t *foot = capt_unit(0, 0, CAPT_FOE), *own = ben_unit(BEN_FARM, 1700, 0, CAPT_BOT);
    FILTER_EDICTS(hall, hall->class_id == BEN_HALL) G_FreeEdict(hall);
    T_NULL(ben_base(player));
    own->data.UnitBalance = &marked;
    T_EQ(ben_base(player), foot);
    own->script_unit_types_removed = 1u << WC3_UNIT_TYPE_TOWNHALL; /* UnitRemoveType */
    T_NULL(ben_base(player));
    ben_end();
}

/* A wall from the south of the world almost to its north: the Footman behind it is the nearer one as the crow flies.
 * Above trees or rocks, where nobody walks, it would be a flyer, and that is as far as the crow flies. */
TEST(wc3_bot_enemy, base_is_measured_on_foot) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    player_t *player = ben_begin();
    edict_t *behind = capt_unit(400, 0, CAPT_FOE), *around = capt_unit(-200, -1700, CAPT_FOE);
    T_EQ(ben_base(player), behind);
    memset(cells, 0, sizeof(cells));
    ben_wall(cells, MAKE(box2_t, .min = {0, -2048}, .max = {64, 1536}));
    capt_world(cells);
    T_EQ(ben_base(player), around);
    ben_wall(cells, MAKE(box2_t, .min = {320, -64}, .max = {512, 64}));
    capt_world(cells);
    T_EQ(ben_base(player), behind);
    ben_end();
}

/* Every building stands on ground nobody walks on, its own. At either end of the way that does not count: the Farm is
 * reached round the wall, neither straight through it nor not at all. */
TEST(wc3_bot_enemy, base_is_reached_over_the_ground_of_both_buildings) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    static struct { uint16_t width, height; color32_t map[64]; } core = { .width = 8, .height = 8 };
    player_t *player = ben_begin();
    edict_t *farm = ben_unit(BEN_FARM, 512, 0, CAPT_FOE), *around = capt_unit(-200, -1700, CAPT_FOE), *hall = NULL;
    FILTER_EDICTS(it, it->class_id == BEN_HALL) hall = it;
    memset(cells, 0, sizeof(cells));
    ben_wall(cells, MAKE(box2_t, .min = {0, -2048}, .max = {64, 1536}));
    ben_wall(cells, MAKE(box2_t, .min = {512 - 128, -128}, .max = {512 + 128, 128}));
    ben_wall(cells, MAKE(box2_t, .min = {BEN_HOME - 128, -128}, .max = {BEN_HOME + 128, 128}));
    capt_world(cells);
    farm->pathtex = hall->pathtex = (pathTex_t *)&core;
    T_EQ(ben_base(player), around);
    G_FreeEdict(around);
    T_EQ(ben_base(player), farm);
    farm->pathtex = hall->pathtex = NULL;
    ben_end();
}

TEST(wc3_bot_enemy, base_is_nobody_the_army_cannot_walk_to) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    player_t *player = ben_begin();
    edict_t *farm = ben_unit(BEN_FARM, 1700, 0, CAPT_FOE), *fenced = capt_unit(0, 0, CAPT_FOE);
    T_EQ(ben_base(player), fenced);
    memset(cells, 0, sizeof(cells));
    ben_wall(cells, MAKE(box2_t, .min = {-256, -256}, .max = {256, -192}));
    ben_wall(cells, MAKE(box2_t, .min = {-256, 192}, .max = {256, 256}));
    ben_wall(cells, MAKE(box2_t, .min = {-256, -256}, .max = {-192, 256}));
    ben_wall(cells, MAKE(box2_t, .min = {192, -256}, .max = {256, 256}));
    capt_world(cells);
    T_EQ(ben_base(player), farm);
    G_FreeEdict(farm);
    T_NULL(ben_base(player));
    ben_end();
}

TEST(wc3_bot_enemy, base_is_nobody_hidden_unseen_or_out_of_reach_of_blows) {
    player_t *player = ben_begin(), *foe = &game.clients[CAPT_FOE].ps;
    edict_t *farm = ben_unit(BEN_FARM, 1700, 0, CAPT_FOE), *foot = capt_unit(0, 0, CAPT_FOE);
    foot->s.renderfx |= RF_HIDDEN;
    T_EQ(ben_base(player), farm);
    foot->s.renderfx &= ~RF_HIDDEN;
    foot->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    T_EQ(ben_base(player), farm);
    foot->runtime.flags &= ~UNIT_BALANCE_PERMANENT_INVISIBLE;
    G_SetUnitFlag(foot, UNIT_FLAG_INVULNERABLE, true);
    T_EQ(ben_base(player), farm);
    G_SetUnitFlag(foot, UNIT_FLAG_INVULNERABLE, false);
    T_EQ(ben_base(player), foot);
    foot->s.player = PLAYER_NEUTRAL_AGGRESSIVE; /* a creep */
    T_EQ(ben_base(player), farm);
    foot->s.player = CAPT_FOE;
    G_SetPlayerAlliance(player, foe, ALLIANCE_PASSIVE, true);
    T_NULL(ben_base(player));
    ben_end();
}

/* The newest first, and the nearest so far is known on the way. */
TEST(wc3_bot_enemy, base_takes_a_tenth_of_a_second_for_each_enemy) {
    player_t *player = ben_begin();
    edict_t *near = capt_unit(-600, 0, CAPT_FOE), *gone = capt_unit(0, 0, CAPT_FOE), *middle = capt_unit(200, 0, CAPT_FOE);
    capt_unit(900, 0, CAPT_FOE);
    T_ASSERT(!G_BotWaitGetEnemyBase(player));
    G_BotStartGetEnemyBase(player);
    T_ASSERT(G_BotWaitGetEnemyBase(player));
    capt_frame();
    capt_frame();
    T_EQ(G_BotGetEnemyBase(player), middle);
    T_ASSERT(G_BotWaitGetEnemyBase(player));
    G_FreeEdict(gone); /* takes no time of its own */
    capt_frame();
    T_EQ(G_BotGetEnemyBase(player), near);
    T_ASSERT(!G_BotWaitGetEnemyBase(player));
    ben_end();
}

/* Only an enemy with two gold mines has an expansion: his hall at the richer one, wherever he began. */
TEST(wc3_bot_enemy, expansion_is_the_enemy_hall_at_his_richest_mine_of_two) {
    player_t *player = ben_begin();
    edict_t *rich = ben_mine(1000, 1000, 12500), *poor = ben_mine(1000, -1000, 5000);
    edict_t *north = ben_unit(BEN_HALL, 1000, 1640, CAPT_FOE);
    T_NULL(G_BotGetEnemyExpansion(player));
    edict_t *south = ben_unit(BEN_HALL, 1000, -1640, CAPT_FOE);
    T_EQ(G_BotGetEnemyExpansion(player), north);
    rich->resources = 4000;
    T_EQ(G_BotGetEnemyExpansion(player), south);
    south->s.origin2.x = 1000 + 800; /* 1024 from the mine and no longer of it */
    T_NULL(G_BotGetEnemyExpansion(player));
    south->s.origin2.x = 1000;
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, true);
    T_NULL(G_BotGetEnemyExpansion(player));
    (void)poor;
    ben_end();
}

/* Of two mines with as much gold, a building beside one makes it his, and the answer is still the hall. */
TEST(wc3_bot_enemy, expansion_is_a_hall_before_any_other_building) {
    player_t *player = ben_begin();
    ben_mine(1000, 1000, 12500);
    ben_mine(1000, -1000, 12500);
    edict_t *hall = ben_unit(BEN_HALL, 1000, 1640, CAPT_FOE);
    ben_unit(BEN_FARM, 1000, -1640, CAPT_FOE);
    T_EQ(G_BotGetEnemyExpansion(player), hall);
    ben_end();
}

/* The captain rests at CAPT_BASE in the west. */
TEST(wc3_bot_enemy, expansion_is_of_the_enemy_nearest_to_the_attack_captain) {
    player_t *player = ben_begin();
    ben_mine(1700, 1600, 12500);
    ben_mine(1700, -1600, 12500);
    ben_mine(-300, 1600, 12500);
    ben_mine(-300, -1600, 5000);
    ben_unit(BEN_HALL, 1100, 1600, CAPT_FOE);
    ben_unit(BEN_HALL, 1100, -1600, CAPT_FOE);
    edict_t *nearer = ben_unit(BEN_HALL, -900, 1600, BEN_THIRD);
    ben_unit(BEN_HALL, -900, -1600, BEN_THIRD);
    T_EQ(G_BotGetEnemyExpansion(player), nearer);
    ben_end();
}

static void ben_army(uint32_t id, uint32_t count, float x, uint32_t player) {
    FOR_LOOP(i, count) {
        edict_t *unit = id == CAPT_FOOT ? capt_unit(x, 1900 - 64.0f * i, player) : ben_unit(id, x, 1900 - 64.0f * i, player);
        unit->runtime.acquisition_range = 0;
    }
}

/* GetMegaTarget after the next look for one. */
static edict_t *ben_mega(player_t *player) {
    capt_run(BEN_LOOK);
    return G_BotGetMegaTarget(player);
}

/* Ten Footmen weigh 20: more than twice what an enemy with up to four has, and less than that itself is too little. */
TEST(wc3_bot_enemy, mega_target_is_the_hall_of_an_enemy_half_as_strong) {
    player_t *player = ben_begin();
    level.bots[CAPT_BOT].flags |= BOT_WATCH_MEGA;
    edict_t *hall = ben_unit(BEN_HALL, 1700, 0, CAPT_FOE);
    ben_army(CAPT_FOOT, 9, BEN_HOME, CAPT_BOT);
    ben_army(BEN_PEASANT, 20, BEN_HOME - 200, CAPT_BOT); /* workers weigh nothing */
    T_NULL(ben_mega(player));
    ben_army(CAPT_FOOT, 1, BEN_HOME + 100, CAPT_BOT);
    T_NULL(G_BotGetMegaTarget(player)); /* not before the next look */
    T_EQ(ben_mega(player), hall);
    ben_army(CAPT_FOOT, 4, 1700, CAPT_FOE);
    T_EQ(ben_mega(player), hall);
    ben_army(CAPT_FOOT, 1, 1600, CAPT_FOE);
    T_NULL(ben_mega(player));
    ben_end();
}

TEST(wc3_bot_enemy, mega_target_needs_watching_and_a_hall) {
    player_t *player = ben_begin();
    edict_t *hall = ben_unit(BEN_HALL, 1700, 0, CAPT_FOE);
    ben_unit(BEN_FARM, 1700, 600, CAPT_FOE);
    ben_army(CAPT_FOOT, 10, BEN_HOME, CAPT_BOT);
    level.bots[CAPT_BOT].flags &= ~BOT_WATCH_MEGA;
    T_NULL(ben_mega(player));
    level.bots[CAPT_BOT].flags |= BOT_WATCH_MEGA;
    T_EQ(ben_mega(player), hall);
    G_FreeEdict(hall);
    T_NULL(G_BotGetMegaTarget(player));
    T_NULL(ben_mega(player));
    ben_end();
}

/* An enemy's Guard Tower weighs 3, and a Hero 4 and half his level: 1.29.2 found four Paladins too few at level 1 and
 * enough at level 2. */
TEST(wc3_bot_enemy, mega_target_weighs_towers_and_heroes) {
    player_t *player = ben_begin();
    level.bots[CAPT_BOT].flags |= BOT_WATCH_MEGA;
    edict_t *hall = ben_unit(BEN_HALL, 1700, 0, CAPT_FOE);
    ben_army(BEN_PALADIN, 4, BEN_HOME, CAPT_BOT);
    T_NULL(ben_mega(player));
    FILTER_EDICTS(hero, hero->class_id == BEN_PALADIN) hero->unit_state->hero.level = 2;
    T_EQ(ben_mega(player), hall);
    ben_army(CAPT_FOOT, 3, 1700, CAPT_FOE);
    T_EQ(ben_mega(player), hall);
    ben_army(BEN_TOWER, 2, 1600, CAPT_FOE);
    T_NULL(ben_mega(player));
    ben_end();
}

/* Together with those who help it the computer has to outweigh all of its enemies. */
TEST(wc3_bot_enemy, mega_target_waits_until_the_computers_side_is_the_stronger) {
    player_t *player = ben_begin(), *ally = &game.clients[4].ps;
    level.bots[CAPT_BOT].flags |= BOT_WATCH_MEGA;
    ally->number = 4;
    ben_unit(BEN_HALL, 1700, 0, CAPT_FOE);
    edict_t *weak = ben_unit(BEN_HALL, 1700, -1700, BEN_THIRD);
    ben_army(CAPT_FOOT, 10, BEN_HOME, CAPT_BOT);
    ben_army(CAPT_FOOT, 15, 1700, CAPT_FOE);
    ben_army(CAPT_FOOT, 2, 1600, BEN_THIRD);
    ben_army(CAPT_FOOT, 10, BEN_HOME + 200, 4);
    G_SetPlayerAlliance(player, ally, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally, player, ALLIANCE_PASSIVE, true);
    T_NULL(ben_mega(player));
    G_SetPlayerAlliance(ally, player, ALLIANCE_HELP_RESPONSE, true);
    T_EQ(ben_mega(player), weak);
    ben_end();
}

TEST(wc3_bot_enemy, towered_takes_two_that_shoot_within_1200) {
    ben_begin();
    edict_t *farm = ben_unit(BEN_FARM, 0, 0, CAPT_FOE), *first = ben_unit(BEN_TOWER, 0, 600, CAPT_FOE);
    capt_unit(0, 200, CAPT_FOE);
    T_ASSERT(!G_BotIsTowered(farm));
    edict_t *second = ben_unit(BEN_TOWER, 0, -1100, CAPT_FOE);
    T_ASSERT(G_BotIsTowered(farm));
    second->s.origin2.y = -1300;
    T_ASSERT(!G_BotIsTowered(farm));
    second->s.origin2.y = -1100;
    second->unit_state->attack1.type = ATK_NONE; /* a Scout Tower */
    T_ASSERT(!G_BotIsTowered(farm));
    second->unit_state->attack1.type = ATK_PIERCE;
    second->s.player = BEN_THIRD;
    T_ASSERT(!G_BotIsTowered(farm));
    G_SetPlayerAlliance(&game.clients[BEN_THIRD].ps, &game.clients[CAPT_FOE].ps, ALLIANCE_HELP_RESPONSE, true);
    T_ASSERT(G_BotIsTowered(farm));
    T_ASSERT(first->inuse && !G_BotIsTowered(NULL));
    ben_end();
}

/* A game saved between the question and the answer, and with a mega target. */
TEST(wc3_bot_enemy, the_search_goes_on_after_a_load) {
    cstring_t file = Test_TempPath("bot-enemies.bin");
    player_t *player = ben_begin();
    level.bots[CAPT_BOT].flags |= BOT_WATCH_MEGA;
    edict_t *near = capt_unit(0, 0, CAPT_FOE), *far = capt_unit(1000, 0, CAPT_FOE);
    edict_t *hall = ben_unit(BEN_HALL, 1700, 0, CAPT_FOE);
    ben_army(CAPT_FOOT, 10, BEN_HOME, CAPT_BOT);
    T_EQ(ben_mega(player), hall);
    G_BotStartGetEnemyBase(player);
    capt_frame();
    capt_frame();
    T_EQ(G_BotGetEnemyBase(player), far);
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_NULL(G_BotGetEnemyBase(player));
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(G_BotGetMegaTarget(player), hall);
    T_EQ(G_BotGetEnemyBase(player), far);
    T_ASSERT(G_BotWaitGetEnemyBase(player));
    capt_frame();
    T_EQ(G_BotGetEnemyBase(player), near);
    T_ASSERT(!G_BotWaitGetEnemyBase(player));
    G_BotShutdown();
    ben_end();
}
#endif
