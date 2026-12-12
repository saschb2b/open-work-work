#ifdef BZ_TESTS
/*
 * A Human computer stopped building at minute 10 of a Lost Temple game: 49 of 54 food, no House, no Keep, and gold
 * piling up to 7000. human.ai asks BasicExpansion(c_mines < 2, TOWN_HALL) once its mine runs low, and common.ai's
 * StartExpansion ends with "return SetExpansion(peon, hall)": a false ends OneBuildLoop's pass, so nothing after the
 * expansion (the House the food asks for, the Keep, the army) is ever asked. Once the expansion's creeps were dead,
 * GetExpansionFoe was null and SetExpansion was called every two seconds; it took a site only on a straight walkable
 * line from the Peasant in the main base, 4000 units away behind trees and cliffs, so there was none.
 */
#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    BHK_HALL = MAKEFOURCC('h','t','o','w'),
    BHK_PEASANT = MAKEFOURCC('h','p','e','a'),
    BHK_MINE = MAKEFOURCC('n','g','o','l'),
    BHK_PLAYER = 2, // the computer player's slot, as in t_bot.c
    BHK_CELLS = 128, // pathmap cells per side; 4096 world units
    BHK_CELL = 32, // world units per pathmap cell
    BHK_ORIGIN = -512, // world x and y of pathmap cell 0
    BHK_WALL_X = 1536, // world x of the tree line between the main base and the expansion
    BHK_WALL_TOP = 2560, // world y where the tree line ends: the way round is above it
    BHK_HOME_GOLD = 1500, // gold left in the main base's mine: under human.ai's c_gold_owned < 2000
    BHK_EXP_GOLD = 12500, // gold of the expansion's mine, a stock Gold Mine's
    BHK_SITE_REACH = 1024, // world units; the bot's build search around a mine (32 rings of 32)
};

/* 1.29.2's tables cut to what expansion reads: the Town Hall's class and cost, the Peasant's Builds and gathering. */
static const char bhk_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall\"\n"
    "C;X1;Y3;K\"ngol\"\nC;X4;K2000\nC;X6;K1\n"
    "C;X1;Y4;K\"hpea\"\nC;X2;K75\nC;X4;K220\nE\n";
static const char bhk_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"ngol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char bhk_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\n"
    "C;X1;Y2;K\"htow\"\n"
    "C;X1;Y3;K\"hpea\"\nC;X2;K\"htow\"\nE\n";
/* Ahar's stock data: 10 gold a trip (DataC), so the Peasant gathers gold. */
static const char bhk_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Ahar\"\nC;Y3;X2;K\"Ahar\"\nC;Y3;X3;K116\nC;Y3;X4;K1\nC;Y3;X5;K10\nC;Y3;X6;K10\nE\n";

/* The Town Hall takes gold back (Argl), so the search keeps it WC3_GOLD_MINE_MIN_DISTANCE from the mine. */
static const char bhk_unit_abilities_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"Argl\"\nE\n";

static UnitAbilities_t const bhk_gold_mine = { .abilList = "Agld" };
static UnitAbilities_t const bhk_peasant = { .abilList = "Ahar" };
static UnitAbilities_t const bhk_town_hall = { .abilList = "Argl" };

/* The swapped-in tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *rows[5], *old[5];
    player_t *player;
} bhkFix_t;

/* A pathmap with a tree line at BHK_WALL_X from the map's bottom to BHK_WALL_TOP, and walkable ground elsewhere. */
static bhkFix_t bhk_install(void) {
    static uint8_t pathmap[BHK_CELLS * BHK_CELLS];
    bhkFix_t f = { .rows = { parse_slk_string(bhk_balance_slk), parse_slk_string(bhk_ui_slk),
        parse_slk_string(bhk_ability_slk), parse_slk_string(bhk_profile_slk), parse_slk_string(bhk_unit_abilities_slk) } };
    gameClient_t *client = &game.clients[BHK_PLAYER];
    memset(pathmap, 0, sizeof(pathmap));
    for (int32_t y = 0; y < (BHK_WALL_TOP - BHK_ORIGIN) / BHK_CELL; y++)
        FOR_LOOP(x, 2) pathmap[(BHK_WALL_X - BHK_ORIGIN) / BHK_CELL + x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    reset_entities();
    setup_test_world();
    setup_test_pathmap(BHK_CELLS, BHK_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
    f.old[0] = G_SetSLKRows("UnitBalance", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitUI", f.rows[1]);
    f.old[2] = G_SetSLKRows("AbilityData", f.rows[2]);
    f.old[3] = G_SetProfileRows(f.rows[3]);
    f.old[4] = G_SetSLKRows("UnitAbilities", f.rows[4]);
    client->ps.number = BHK_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 7000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2900;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 54;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 49;
    f.player = &client->ps;
    return f;
}

static void bhk_restore(bhkFix_t f) {
    G_BotStop(BHK_PLAYER);
    reset_entities();
    G_SetSLKRows("UnitAbilities", f.old[4]);
    G_SetProfileRows(f.old[3]);
    G_SetSLKRows("AbilityData", f.old[2]);
    G_SetSLKRows("UnitUI", f.old[1]);
    G_SetSLKRows("UnitBalance", f.old[0]);
    FOR_LOOP(i, 5) free_slk_rows(f.rows[i]);
}

static edict_t *bhk_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 190.0f; unit->svflags |= SVF_MONSTER;
    return unit;
}

static edict_t *bhk_mine(float x, float y, int32_t gold) {
    edict_t *mine = bhk_unit(BHK_MINE, x, y, PLAYER_NEUTRAL_PASSIVE, &bhk_gold_mine);
    mine->resources = gold;
    T_ASSERT(S_UnitAbilityEvent(mine, A_UNIT_INIT));
    return mine;
}

/* The main base west of the tree line, the expansion east of it; the way round is past the line's top end. */
static edict_t *bhk_base(bhkFix_t f, edict_t **mine) {
    edict_t *hall = bhk_unit(BHK_HALL, 512, 512, BHK_PLAYER, &bhk_town_hall), *worker;
    hall->s.flags |= EF_BUILDING; hall->aiflags |= AI_IMMOBILE; hall->runtime.flags |= UNIT_BALANCE_BUILDING;
    bhk_mine(512, 1112, BHK_HOME_GOLD);
    *mine = bhk_mine(2560, 512, BHK_EXP_GOLD);
    T_ASSERT(S_UnitTypeReturnsGold(BHK_HALL));
    worker = bhk_unit(BHK_PEASANT, 640, 512, BHK_PLAYER, &bhk_peasant);
    T_EQ(G_BotNextExpansion(f.player), 0);
    T_EQ(G_BotExpansionMine(f.player), *mine);
    T_NULL(G_BotExpansionFoe(f.player));
    T_EQ(G_BotExpansionPeon(f.player), worker);
    T_ASSERT(!CM_LineIsWalkableForRadius(&worker->s.origin2, &(*mine)->s.origin2, worker->collision));
    return worker;
}

/* StartExpansion's SetExpansion(peon, TOWN_HALL) with the expansion behind trees: the Peasant is sent round them to
 * a site by the mine, and the build pass goes on. */
TEST(wc3_bot_human_keep, set_expansion_sends_the_peasant_to_a_mine_behind_trees) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);

    T_ASSERT(G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, BHK_HALL);
    T_NOT_NULL(worker->goalentity);
    if (worker->goalentity) {
        float const dist = Vector2_distance(&worker->goalentity->s.origin2, &mine->s.origin2);
        T_ASSERT(dist >= WC3_GOLD_MINE_MIN_DISTANCE && dist <= BHK_SITE_REACH);
        T_ASSERT(worker->goalentity->s.origin2.x > BHK_WALL_X); /* the mine's side of the trees */
    }
    bhk_restore(f);
}

/* The site is taken on the mine's side: a mine walled in on every side has none, and the request is refused rather
 * than sending the Peasant to a site it cannot reach. */
TEST(wc3_bot_human_keep, set_expansion_refuses_a_mine_walled_in) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);
    static uint8_t walled[BHK_CELLS * BHK_CELLS];
    int32_t const mx = (2560 - BHK_ORIGIN) / BHK_CELL, my = (512 - BHK_ORIGIN) / BHK_CELL, r = 6;

    memset(walled, 0, sizeof(walled));
    for (int32_t y = my - r; y <= my + r; y++) for (int32_t x = mx - r; x <= mx + r; x++)
        if (abs(x - mx) == r || abs(y - my) == r) walled[x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(BHK_CELLS, BHK_CELLS, walled);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
    T_ASSERT(!CM_LineIsWalkableForRadius(&mine->s.origin2, &worker->s.origin2, worker->collision));
    T_ASSERT(!G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, 0u);
    bhk_restore(f);
}
#endif
