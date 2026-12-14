#ifdef BZ_TESTS
/*
 * A Night Elf computer stopped building at its first Moon Well or two (20 or 30 food) with thousands of gold, and
 * planted no second Tree of Life. G_BotBuildNearTown took any Wisp that builds, also one inside its Entangled Mine:
 * the order was accepted, but a Wisp in the mine is cargo and never walked to the site. Its build_project stayed set,
 * and G_BotBuildPending, which keeps building orders one at a time, refused every later building for the rest of the
 * game ("stop=no_worker_or_build_site" for every Moon Well, Ancient and Tree of Life in a 20-minute Lost Temple game).
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void reset_entities(void);
void unit_stand(edict_t *self);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void CM_ProcessPathJobs(uint32_t work_budget);
extern float HARVEST_RANGE;

enum {
    BEF_TREE = MAKEFOURCC('e','t','o','l'),
    BEF_ENTANGLED = MAKEFOURCC('e','g','o','l'),
    BEF_MINE = MAKEFOURCC('n','g','o','l'),
    BEF_WISP = MAKEFOURCC('e','w','s','p'),
    BEF_WELL = MAKEFOURCC('e','m','o','w'),
    BEF_ALTAR = MAKEFOURCC('e','a','t','e'),
    BEF_PLAYER = 2, // the computer player's slot, as in t_bot.c
    BEF_CELLS = 64, // pathmap cells per side; 2048 world units around the base
    BEF_GOLD = 5000, // gold and lumber to spare, as the stalled computer had
    BEF_FOOD = 30, // food used and made: the Tree of Life and two Moon Wells, all used
    BEF_MINERS = 4, // elf.ai's HarvestGold(TownWithMine(), 4)
    BEF_REACH = 116, // world units; the gathering range t_movement.c's Wisp tests use
};

/* 1.29.2's tables cut to what building reads: costs, Builds, and the Wisp's gathering. */
static const char bef_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"etol\"\nC;X2;K340\nC;X3;K185\nC;X4;K1300\nC;X5;K110\nC;X6;K1\n"
    "C;X1;Y3;K\"egol\"\nC;X4;K800\nC;X5;K5\nC;X6;K1\n"
    "C;X1;Y4;K\"ngol\"\nC;X4;K2000\nC;X6;K1\n"
    "C;X1;Y5;K\"emow\"\nC;X2;K180\nC;X3;K40\nC;X4;K600\nC;X5;K50\nC;X6;K1\n"
    "C;X1;Y6;K\"eate\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\nE\n";
static const char bef_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"etol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"egol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"ngol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y5;K\"emow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y6;K\"eate\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char bef_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y5;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\n"
    "C;X1;Y2;K\"etol\"\nC;X1;Y3;K\"emow\"\nC;X1;Y4;K\"eate\"\n"
    "C;X1;Y5;K\"ewsp\"\nC;X2;K\"etol,emow,eate\"\nE\n";
/* Rng of Aenc is 64 so the miners fly to the mine; Awha takes lumber 900 out. */
static const char bef_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Aegm\"\nC;Y3;X2;K\"Aegm\"\nC;Y3;X4;K10\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"Aenc\"\nC;Y4;X2;K\"Aenc\"\nC;Y4;X3;K64\nC;Y4;X4;K5\n"
    "C;Y5;X1;K\"Awha\"\nC;Y5;X2;K\"Awha\"\nC;Y5;X3;K900\nC;Y5;X4;K5\nC;Y5;X6;K8\nE\n";

/* The 1.29.2 ability lists of Units\UnitAbilities.slk, cut to what gathering reads. */
static UnitAbilities_t const bef_tree_of_life = { .abilList = "Aent,Arlm" };
static UnitAbilities_t const bef_gold_mine = { .abilList = "Agld" };
static UnitAbilities_t const bef_entangled_mine = { .abilList = "Aenc,Aegm" };
static UnitAbilities_t const bef_wisp = { .abilList = "Awha" };
static UnitBalance_t const bef_hall_balance = { .type = "TownHall" };

/* The swapped-in tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *rows[4], *old[4];
    player_t *player;
} befFix_t;

static befFix_t bef_install(void) {
    static uint8_t pathmap[BEF_CELLS * BEF_CELLS];
    befFix_t f = { .rows = { parse_slk_string(bef_balance_slk), parse_slk_string(bef_ui_slk),
        parse_slk_string(bef_ability_slk), parse_slk_string(bef_profile_slk) } };
    gameClient_t *client = &game.clients[BEF_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(BEF_CELLS, BEF_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0.0f, 0.0f}, .max = {2048.0f, 2048.0f}));
    f.old[0] = G_SetSLKRows("UnitBalance", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitUI", f.rows[1]);
    f.old[2] = G_SetSLKRows("AbilityData", f.rows[2]);
    f.old[3] = G_SetProfileRows(f.rows[3]);
    client->ps.number = BEF_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = BEF_GOLD;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = BEF_GOLD;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = BEF_FOOD;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = BEF_FOOD;
    f.player = &client->ps;
    G_BotClearHarvest(f.player);
    return f;
}

static void bef_restore(befFix_t f) {
    G_BotClearHarvest(f.player);
    G_BotStop(BEF_PLAYER);
    reset_entities();
    G_SetProfileRows(f.old[3]);
    G_SetSLKRows("AbilityData", f.old[2]);
    G_SetSLKRows("UnitUI", f.old[1]);
    G_SetSLKRows("UnitBalance", f.old[0]);
    FOR_LOOP(i, 4) free_slk_rows(f.rows[i]);
}

static edict_t *bef_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 300.0f; unit->svflags |= SVF_MONSTER;
    return unit;
}

/* The unit of the player with this build order, or NULL. */
static edict_t *bef_builder(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == BEF_PLAYER && ent->orders && ent->orders->build_project == class_id)
        return ent;
    return NULL;
}

/* elf.ai's base at 30 food: a Tree of Life, its Entangled Mine with four Wisps inside, and a fifth Wisp outside.
 * The miners are the older units, so the builder search meets them first. */
TEST(wc3_bot_elf_food, a_wisp_in_the_entangled_mine_takes_no_build_order) {
    befFix_t f = bef_install();
    edict_t *tree = bef_unit(BEF_TREE, 512, 512, BEF_PLAYER, &bef_tree_of_life), *wisp[BEF_MINERS], *free, *builder;
    edict_t *mine = bef_unit(BEF_MINE, 832, 512, PLAYER_NEUTRAL_PASSIVE, &bef_gold_mine);
    edict_t *entangled = bef_unit(BEF_ENTANGLED, 832, 512, BEF_PLAYER, &bef_entangled_mine);

    tree->data.UnitBalance = &bef_hall_balance;
    mine->resources = BEF_GOLD;
    T_ASSERT(S_MineOverlayBind(entangled, mine));
    FOR_LOOP(i, BEF_MINERS) wisp[i] = bef_unit(BEF_WISP, 560 + 16.0f * i, 512, BEF_PLAYER, &bef_wisp);
    G_BotHarvest(f.player, 0, BEF_MINERS, true);
    FOR_LOOP(i, BEF_MINERS) {
        for (int tick = 0; tick < 400 && wisp[i]->currentmove && !S_CargoTransportForUnit(wisp[i]); tick++)
            wisp[i]->currentmove->think(wisp[i]);
        T_EQ(S_CargoTransportForUnit(wisp[i]), entangled);
    }
    free = bef_unit(BEF_WISP, 512, 256, BEF_PLAYER, &bef_wisp);

    /* elf.ai's SetBuildUnit(3, MOON_WELL): the Wisp outside goes, none of the miners. */
    T_ASSERT(G_BotProduce(f.player, 1, BEF_WELL, -1));
    builder = bef_builder(BEF_WELL);
    T_EQ(builder, free);
    FOR_LOOP(i, BEF_MINERS) {
        T_EQ(wisp[i]->orders->build_project, 0u);
        T_EQ(S_CargoTransportForUnit(wisp[i]), entangled);
    }
    bef_restore(f);
}

/* With every Wisp in the mine there is no builder: the request waits instead of leaving an order nobody carries out,
 * so it is taken as soon as a Wisp is outside. */
TEST(wc3_bot_elf_food, no_wisp_outside_leaves_no_pending_order) {
    befFix_t f = bef_install();
    edict_t *tree = bef_unit(BEF_TREE, 512, 512, BEF_PLAYER, &bef_tree_of_life), *wisp[BEF_MINERS], *free;
    edict_t *mine = bef_unit(BEF_MINE, 832, 512, PLAYER_NEUTRAL_PASSIVE, &bef_gold_mine);
    edict_t *entangled = bef_unit(BEF_ENTANGLED, 832, 512, BEF_PLAYER, &bef_entangled_mine);

    tree->data.UnitBalance = &bef_hall_balance;
    mine->resources = BEF_GOLD;
    T_ASSERT(S_MineOverlayBind(entangled, mine));
    FOR_LOOP(i, BEF_MINERS) wisp[i] = bef_unit(BEF_WISP, 560 + 16.0f * i, 512, BEF_PLAYER, &bef_wisp);
    G_BotHarvest(f.player, 0, BEF_MINERS, true);
    FOR_LOOP(i, BEF_MINERS) {
        for (int tick = 0; tick < 400 && wisp[i]->currentmove && !S_CargoTransportForUnit(wisp[i]); tick++)
            wisp[i]->currentmove->think(wisp[i]);
        T_EQ(S_CargoTransportForUnit(wisp[i]), entangled);
    }

    T_ASSERT(!G_BotProduce(f.player, 1, BEF_WELL, -1));
    T_NULL(bef_builder(BEF_WELL));
    free = bef_unit(BEF_WISP, 512, 256, BEF_PLAYER, &bef_wisp);
    T_ASSERT(G_BotProduce(f.player, 1, BEF_ALTAR, -1));
    T_EQ(bef_builder(BEF_ALTAR), free);
    bef_restore(f);
}

/* A tree of the stock 4x4 pathing (every cell blocked), as t_movement.c sets one up. */
static edict_t *bef_tree(float x, float y) {
    static color32_t cells[16];
    pathTex_t *path = gi.MemAlloc(sizeof(*path) + sizeof(cells));
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE; tree->health.value = tree->health.max_value = 100;
    FOR_LOOP(i, 16) cells[i].b = 255;
    path->width = path->height = 4; memcpy(path->map, cells, sizeof(cells));
    tree->pathtex = G_GetDestructable(tree)->alive_pathtex = path;
    G_GetDestructable(tree)->placement_solid = G_GetDestructable(tree)->pathing_active = true;
    return tree;
}

/* The same stall from minute 3 on, with nothing pending and ten Wisps free to build: every one gathered lumber. A Wisp
 * at work stands at its tree's centre, inside the tree's pathing, and the site search, which takes a site only on a
 * walkable line from the builder, found none from there. */
TEST(wc3_bot_elf_food, a_wisp_gathering_lumber_takes_the_build_order) {
    befFix_t f = bef_install();
    edict_t *hall = bef_unit(BEF_TREE, 512, 512, BEF_PLAYER, &bef_tree_of_life), *tree = bef_tree(512, 896), *wisp;
    float const old_range = HARVEST_RANGE;

    hall->data.UnitBalance = &bef_hall_balance;
    CM_BakeStaticObstacles();
    wisp = bef_unit(BEF_WISP, 512, 832, BEF_PLAYER, &bef_wisp);
    HARVEST_RANGE = BEF_REACH; /* the Wisp's walk reads the gathering range Ahar's A_INIT leaves, as t_movement.c */
    T_ASSERT(unit_issuetargetorder(wisp, "smart", tree));
    for (int tick = 0; tick < 256 && strcmp(wisp->currentmove->animation, "stand lumber"); tick++) {
        level.time += FRAMETIME;
        CM_ProcessPathJobs(4096);
        wisp->currentmove->think(wisp);
    }
    T_STREQ(wisp->currentmove->animation, "stand lumber");
    T_ASSERT(!CM_PointIsPathableForRadius(&wisp->s.origin2, wisp->collision));

    T_ASSERT(G_BotProduce(f.player, 1, BEF_WELL, -1));
    T_EQ(bef_builder(BEF_WELL), wisp);
    HARVEST_RANGE = old_range;
    bef_restore(f);
}

#endif
