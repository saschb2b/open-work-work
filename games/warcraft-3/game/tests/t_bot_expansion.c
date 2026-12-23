#ifdef BZ_TESTS

/* Which Gold Mine a computer takes next (#3392), as 1.29.2 answers it on Plunder Isle, measured with
 * tools/parity/probes/ai-next-expansion.j (docs/games/warcraft-3/player-ai-expansion.md). Ours took the one nearest as the
 * crow flies: two computers of Twisted Meadows stood before the guards of a mine nobody can walk to until the game's end. */
#include "t_enemy_fixture.h"

#define BNE_NEAR MAKE(vec2_t, 320, 896) // world units; the site nearer to the computer's home, straight and on foot
#define BNE_FAR MAKE(vec2_t, 1504, -1696) // world units; the other one, 2850 from it

enum {
    BNE_GOLD = 12500, // gold of a stock Gold Mine
    BNE_LOOK = 10000, // ms between two looks for a site
    BNE_HAUNTED = MAKEFOURCC('u','g','o','l'),
};

/* The computer with a Gold Mine of its own 600 south of its Town Hall, and the two sites. */
typedef struct {
    player_t *player;
    edict_t *near, *far;
} bneFix_t;

/* Its home is chosen as if its AI had started with all that in place: the ways begin between the hall and that mine. */
static bneFix_t bne_begin(void) {
    bneFix_t f = { .player = ben_begin() };
    ben_mine(BEN_HOME, -600, BNE_GOLD);
    f.near = ben_mine(BNE_NEAR.x, BNE_NEAR.y, BNE_GOLD);
    f.far = ben_mine(BNE_FAR.x, BNE_FAR.y, BNE_GOLD);
    level.bots[CAPT_BOT].home.valid = false;
    G_BotTownHome(&level.bots[CAPT_BOT]);
    return f;
}

/* The mine a script is told of once the last answer no longer stands. */
static edict_t *bne_next(bneFix_t f) {
    level.time += BNE_LOOK + FRAMETIME;
    int32_t const site = G_BotNextExpansion(f.player);
    edict_t *mine = G_BotExpansionMine(f.player);
    T_EQ(site >= 0, mine != NULL);
    return mine;
}

/* Trees round a place, their inner side 192 from it. */
static void bne_ring(uint8_t *cells, vec2_t at) {
    capt_wall(cells, MAKE(box2_t, .min = {at.x - 256, at.y - 256}, .max = {at.x + 256, at.y - 192}));
    capt_wall(cells, MAKE(box2_t, .min = {at.x - 256, at.y + 192}, .max = {at.x + 256, at.y + 256}));
    capt_wall(cells, MAKE(box2_t, .min = {at.x - 256, at.y - 256}, .max = {at.x - 192, at.y + 256}));
    capt_wall(cells, MAKE(box2_t, .min = {at.x + 192, at.y - 256}, .max = {at.x + 256, at.y + 256}));
}

/* The world again, with trees round the near site, the far one, both or neither. */
static void bne_shut(bool near, bool far) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    if (near) bne_ring(cells, BNE_NEAR);
    if (far) bne_ring(cells, BNE_FAR);
    capt_world(cells);
}

/* A wall from the north of the world almost to its south: the way to the near site is the longer one then. */
TEST(wc3_bot_expansion, the_nearest_is_the_one_on_foot) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    bneFix_t f = bne_begin();
    T_EQ(bne_next(f), f.near);
    T_FEQ(G_BotExpansionPosition(f.player).x, BNE_NEAR.x, 0.001f);
    T_FEQ(G_BotExpansionPosition(f.player).y, BNE_NEAR.y, 0.001f);
    capt_wall(cells, MAKE(box2_t, .min = {-96, -1408}, .max = {-32, 2048}));
    capt_world(cells);
    T_EQ(bne_next(f), f.far);
    ben_end();
}

/* It is not where a script puts its captains, but it moves when the hall there is lost (t_captain_home.c). */
TEST(wc3_bot_expansion, the_way_begins_at_the_computers_home) {
    bneFix_t f = bne_begin();
    edict_t *main = G_BotTown(f.player, 0);
    G_BotSetCaptainHome(f.player, 3, BNE_FAR.x, BNE_FAR.y);
    ben_unit(BEN_HALL, -600, -1900, CAPT_BOT); /* this one works the first mine too */
    T_EQ(bne_next(f), f.near);
    G_DeferScriptUnitRemoval(main);
    T_EQ(bne_next(f), f.far);
    ben_end();
}

TEST(wc3_bot_expansion, one_nobody_can_walk_to_is_the_last_choice) {
    bneFix_t f = bne_begin();
    bne_shut(true, false);
    T_EQ(bne_next(f), f.far);
    bne_shut(true, true);
    T_EQ(bne_next(f), f.near); /* as the crow flies */
    ben_end();
}

TEST(wc3_bot_expansion, one_with_an_enemy_player_is_the_second_choice) {
    bneFix_t f = bne_begin();
    edict_t *foe = capt_unit(BNE_NEAR.x - 1600, BNE_NEAR.y, CAPT_FOE);
    T_EQ(bne_next(f), f.near);
    capt_put(foe, BNE_NEAR.x - 1400, BNE_NEAR.y);
    T_EQ(bne_next(f), f.far);
    edict_t *farm = ben_unit(BEN_FARM, BNE_FAR.x, BNE_FAR.y + 800, CAPT_FOE);
    T_EQ(bne_next(f), f.near);
    G_FreeEdict(foe);
    bne_shut(true, false);
    T_EQ(bne_next(f), f.far); /* rather fight for a mine than for one that nobody can walk to */
    G_FreeEdict(farm);
    ben_end();
}

/* Its script asks GetExpansionFoe about them and sends the army. */
TEST(wc3_bot_expansion, creeps_hold_no_mine) {
    bneFix_t f = bne_begin();
    edict_t *creep = capt_unit(BNE_NEAR.x, BNE_NEAR.y - 700, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotExpansionFoe(f.player), creep);
    ben_end();
}

TEST(wc3_bot_expansion, a_site_has_more_than_600_gold) {
    bneFix_t f = bne_begin();
    f.near->resources = 600;
    T_EQ(bne_next(f), f.far);
    f.near->resources = 601;
    T_EQ(bne_next(f), f.near);
    ben_end();
}

/* The computer's own or an ally's, within 1200. An enemy's makes it the second choice only: with nothing else left the
 * computer goes for his base. */
TEST(wc3_bot_expansion, a_hall_of_the_computers_side_takes_it) {
    bneFix_t f = bne_begin();
    player_t *third = &game.clients[BEN_THIRD].ps;
    G_SetPlayerAlliance(f.player, third, ALLIANCE_PASSIVE, true);
    edict_t *hall = ben_unit(BEN_HALL, BNE_NEAR.x, BNE_NEAR.y - 1250, BEN_THIRD);
    T_EQ(bne_next(f), f.near);
    capt_put(hall, BNE_NEAR.x, BNE_NEAR.y - 1150);
    T_EQ(bne_next(f), f.far);
    hall->s.player = CAPT_BOT;
    T_EQ(bne_next(f), f.far);
    hall->s.player = CAPT_FOE;
    T_EQ(bne_next(f), f.far);
    f.far->resources = 0;
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotExpansionFoe(f.player), hall);
    G_SetPlayerAlliance(f.player, third, ALLIANCE_PASSIVE, false);
    ben_end();
}

/* A computer's finished hall works the mine nearest to it on foot, up to 2560 away. Another computer's counts when that one
 * comes to its help. */
TEST(wc3_bot_expansion, a_computers_hall_takes_the_mine_it_works_from_farther_off) {
    bneFix_t f = bne_begin();
    player_t *third = &game.clients[BEN_THIRD].ps;
    G_SetPlayerAlliance(f.player, third, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(third, f.player, ALLIANCE_HELP_RESPONSE, true);
    edict_t *hall = ben_unit(BEN_HALL, BNE_NEAR.x + 1500, BNE_NEAR.y, BEN_THIRD); /* its player is no computer yet */
    T_EQ(bne_next(f), f.near);
    T_ASSERT(G_BotStart(third, "test_idle.ai", BOT_MELEE));
    T_EQ(bne_next(f), f.far);
    G_SetPlayerAlliance(third, f.player, ALLIANCE_HELP_RESPONSE, false);
    T_EQ(bne_next(f), f.near);
    G_BotStop(BEN_THIRD);
    hall->s.player = CAPT_BOT;
    T_EQ(bne_next(f), f.far);
    G_AddConstruction(hall);
    T_EQ(bne_next(f), f.near);
    G_SetPlayerAlliance(f.player, third, ALLIANCE_PASSIVE, false);
    ben_end();
}

TEST(wc3_bot_expansion, a_haunted_mine_of_the_computers_side_takes_it) {
    bneFix_t f = bne_begin();
    edict_t *haunted = ben_unit(BNE_HAUNTED, BNE_NEAR.x, BNE_NEAR.y, CAPT_BOT);
    T_EQ(bne_next(f), f.far);
    f.far->resources = 0;
    T_NULL(bne_next(f));
    haunted->s.player = CAPT_FOE;
    T_EQ(bne_next(f), f.near);
    ben_end();
}

/* It is asked once a second or more often, by every expansion native, and looks for a way to every mine of the map. */
TEST(wc3_bot_expansion, an_answer_stands_for_ten_seconds) {
    bneFix_t f = bne_begin();
    f.near->resources = 0;
    T_EQ(bne_next(f), f.far);
    f.near->resources = BNE_GOLD;
    level.time += BNE_LOOK;
    T_EQ(G_BotExpansionMine(f.player), f.far);
    level.time += FRAMETIME;
    T_EQ(G_BotExpansionMine(f.player), f.near);
    f.near->resources = 600; /* and as long as there is something to it */
    T_EQ(G_BotExpansionMine(f.player), f.far);
    G_FreeEdict(f.far);
    T_NULL(G_BotExpansionMine(f.player));
    f.near->resources = BNE_GOLD;
    level.time += BNE_LOOK;
    T_EQ(G_BotNextExpansion(f.player), -1);
    level.time += FRAMETIME;
    T_EQ(G_BotExpansionMine(f.player), f.near);
    ben_end();
}

/* 1.29.2 numbers the sites in the order their mines were made. The computer's own is the first here. */
TEST(wc3_bot_expansion, a_site_has_the_number_of_its_mine) {
    bneFix_t f = bne_begin();
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotNextExpansion(f.player), 1);
    G_FreeEdict(f.near);
    f.near = ben_mine(BNE_NEAR.x, BNE_NEAR.y, BNE_GOLD);
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotNextExpansion(f.player), 2);
    ben_end();
}

/* Up to 2240 units on foot. The gold of both counts, and the place is the older one's. */
TEST(wc3_bot_expansion, two_mines_close_together_are_one_site) {
    bneFix_t f = bne_begin();
    edict_t *second = ben_mine(BNE_NEAR.x + 1280, BNE_NEAR.y, BNE_GOLD);
    f.near->resources = 100;
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotNextExpansion(f.player), 1);
    second->resources = 500;
    T_EQ(bne_next(f), f.far);
    second->resources = BNE_GOLD;
    capt_put(second, -1900, 1990); /* 2470 from the nearest one it is a site of its own */
    T_EQ(bne_next(f), second);
    T_EQ(G_BotNextExpansion(f.player), 3);
    ben_end();
}

/* common.ai's ExpansionAttack asks for a place other than -1. Ours answered (0, 0) and the army went to the map's middle. */
TEST(wc3_bot_expansion, no_site_is_at_minus_one) {
    bneFix_t f = bne_begin();
    f.near->resources = f.far->resources = 0;
    T_NULL(bne_next(f));
    T_EQ(G_BotNextExpansion(f.player), -1);
    T_FEQ(G_BotExpansionPosition(f.player).x, -1.0f, 0.0f);
    T_FEQ(G_BotExpansionPosition(f.player).y, -1.0f, 0.0f);
    T_NULL(G_BotExpansionFoe(f.player));
    ben_end();
}

/* One in the midst of trees is in nobody's way. The army went for such a one and never came to blows. */
TEST(wc3_bot_expansion, its_foe_is_the_nearest_on_foot) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    bneFix_t f = bne_begin();
    vec2_t const den = { BNE_NEAR.x, BNE_NEAR.y - 704 };
    edict_t *shut = capt_unit(den.x, den.y, PLAYER_NEUTRAL_AGGRESSIVE);
    edict_t *open = capt_unit(BNE_NEAR.x + 1100, BNE_NEAR.y, PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(bne_next(f), f.near);
    T_EQ(G_BotExpansionFoe(f.player), shut);
    bne_ring(cells, den);
    capt_world(cells);
    T_EQ(G_BotExpansionFoe(f.player), open);
    G_FreeEdict(open);
    T_NULL(G_BotExpansionFoe(f.player));
    ben_end();
}

TEST(wc3_bot_expansion, an_answer_stands_after_a_load) {
    cstring_t file = Test_TempPath("bot-expansion.bin");
    bneFix_t f = bne_begin();
    f.near->resources = 0;
    T_EQ(bne_next(f), f.far);
    f.near->resources = BNE_GOLD;
    level.time += BNE_LOOK;
    T_ASSERT(WriteGame(file));
    G_BotShutdown();
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(G_BotExpansionMine(f.player), f.far);
    T_EQ(G_BotNextExpansion(f.player), 2);
    level.time += FRAMETIME;
    T_EQ(G_BotExpansionMine(f.player), f.near);
    G_BotShutdown();
    ben_end();
}
#endif
