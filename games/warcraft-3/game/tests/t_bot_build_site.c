#ifdef BZ_TESTS
/*
 * Where a Human computer builds (#1414), measured in 1.29.2 on a flat map: a Town Hall at (0, 0), a Gold Mine, five
 * Peasants 320 from the hall toward the mine, and a script asking only for Farms or only for Altars of Kings
 * (docs/games/warcraft-3/ai-build-site.md, runs fbB, fbBalt and fbE). Open Work Work searched 32-unit rings round the
 * hall and put the first Farm at (-320, -320), in the Peasants' path to the mine, where 1.29.2 took (-576, 64).
 */
#include "t_utils.h"

enum {
    BBS_HALL = MAKEFOURCC('h','t','o','w'),
    BBS_FARM = MAKEFOURCC('h','h','o','u'),
    BBS_ALTAR = MAKEFOURCC('h','a','l','t'),
    BBS_MINE = MAKEFOURCC('n','g','o','l'),
    BBS_PEASANT = MAKEFOURCC('h','p','e','a'),
    BBS_PLAYER = 2, // the computer player's slot, as in t_bot.c
    BBS_CELLS = 128, // pathmap cells per side; 4096 world units centred on the hall
    BBS_GOLD = 50000, // the probe's gold and lumber: every request can be paid
    BBS_PEASANTS = 5, // the probe's Peasants
};
#define BBS_HALF 2048.0f // world units; half the test map's side
#define BBS_EPS 0.01f // world units; sites are exact multiples of 32

/* 1.29.2's path textures of the four structures: 16x16Simple, 4x4SimpleSolid, 10x10Simple, 16x16Goldmine. */
static char const bbs_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"race\"\nC;Y1;X3;K\"pathTex\"\nC;Y1;X4;K\"buffRadius\"\nC;Y1;X5;K\"buffType\"\n"
    "C;Y2;X1;K\"htow\"\nC;Y2;X2;K\"human\"\nC;Y2;X3;K\"PathTextures\\16x16Simple.tga\"\nC;Y2;X4;K8\nC;Y2;X5;K\"townhall\"\n"
    "C;Y3;X1;K\"hhou\"\nC;Y3;X2;K\"human\"\nC;Y3;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\n"
    "C;Y4;X1;K\"halt\"\nC;Y4;X2;K\"human\"\nC;Y4;X3;K\"PathTextures\\10x10Simple.tga\"\nC;Y4;X4;K9\nC;Y4;X5;K\"factory\"\n"
    "C;Y5;X1;K\"ngol\"\nC;Y5;X2;K\"other\"\nC;Y5;X3;K\"PathTextures\\16x16Goldmine.tga\"\nC;Y5;X4;K7\nC;Y5;X5;K\"resource\"\n"
    "C;Y6;X1;K\"hpea\"\nC;Y6;X2;K\"human\"\n"
    "C;Y7;X1;K\"hwtw\"\nC;Y7;X2;K\"human\"\nC;Y7;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\nC;Y7;X4;K15\nC;Y7;X5;K\"buffer\"\nE\n";
static char const bbs_balance_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"goldcost\"\nC;Y1;X3;K\"lumbercost\"\nC;Y1;X4;K\"realHP\"\n"
    "C;Y1;X5;K\"bldtm\"\nC;Y1;X6;K\"isbldg\"\nC;Y1;X7;K\"preventPlace\"\n"
    "C;Y2;X1;K\"htow\"\nC;Y2;X2;K385\nC;Y2;X3;K205\nC;Y2;X4;K1500\nC;Y2;X5;K180\nC;Y2;X6;K1\nC;Y2;X7;K\"unbuildable\"\n"
    "C;Y3;X1;K\"hhou\"\nC;Y3;X2;K80\nC;Y3;X3;K20\nC;Y3;X4;K500\nC;Y3;X5;K35\nC;Y3;X6;K1\nC;Y3;X7;K\"unbuildable\"\n"
    "C;Y4;X1;K\"halt\"\nC;Y4;X2;K180\nC;Y4;X3;K50\nC;Y4;X4;K900\nC;Y4;X5;K60\nC;Y4;X6;K1\nC;Y4;X7;K\"unbuildable\"\n"
    "C;Y5;X1;K\"ngol\"\nC;Y5;X4;K2000\nC;Y5;X6;K1\n"
    "C;Y6;X1;K\"hwtw\"\nC;Y6;X4;K300\nC;Y6;X6;K1\nE\n";
static char const bbs_ui_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"isbldg\"\nC;Y1;X3;K\"file\"\n"
    "C;Y2;X1;K\"htow\"\nC;Y2;X2;K1\nC;Y2;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y3;X1;K\"hhou\"\nC;Y3;X2;K1\nC;Y3;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y4;X1;K\"halt\"\nC;Y4;X2;K1\nC;Y4;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y5;X1;K\"ngol\"\nC;Y5;X2;K1\nC;Y5;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static char const bbs_ability_slk[] =
    "ID;PWXL;N;E\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nE\n";

static UnitAbilities_t const bbs_mine_abilities = { .abilList = "Agld" };
static UnitBalance_t const bbs_hall_balance = { .type = "TownHall" };
static UnitProfile_t const bbs_peasant_profile = { .builds = "hhou,halt,hwtw" };

/* The swapped-in tables and asset reader of one test, and what they replaced. */
typedef struct {
    slkTestData_t *rows[4], *old[4];
    player_t *player;
} bbsFix_t;

static __typeof__(gi.AccessAsset) bbs_old_access;

/* A 24-bit TGA of SIZE texels: an unbuildable ring BORDER texels wide (blue) round a solid core (red and blue). */
static gameAssetIO_t bbs_tga(uint32_t size, uint32_t border) {
    uint8_t *tga = calloc(1, 18 + size * size * 3);
    tga[2] = 2, tga[12] = (uint8_t)size, tga[14] = (uint8_t)size, tga[16] = 24;
    FOR_LOOP(y, size) FOR_LOOP(x, size) {
        bool const core = x >= border && y >= border && x < size - border && y < size - border;
        tga[18 + (y * size + x) * 3] = 255, tga[18 + (y * size + x) * 3 + 2] = core ? 255 : 0;
    }
    return (gameAssetIO_t){ .bytes = tga, .size = 18 + size * size * 3 };
}

/* Serves the four path textures; every other file comes from the fixture archive. */
static bool bbs_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path) {
        if (!strcasecmp(path, "PathTextures\\16x16Simple.tga")) return *io = bbs_tga(16, 2), true;
        if (!strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga")) return *io = bbs_tga(4, 0), true;
        if (!strcasecmp(path, "PathTextures\\10x10Simple.tga")) return *io = bbs_tga(10, 2), true;
        if (!strcasecmp(path, "PathTextures\\16x16Goldmine.tga")) return *io = bbs_tga(16, 4), true;
    }
    return bbs_old_access(path, mode, io);
}

static bbsFix_t bbs_install(void) {
    static uint8_t pathmap[BBS_CELLS * BBS_CELLS];
    bbsFix_t f = { .rows = { parse_slk_string(bbs_data_slk), parse_slk_string(bbs_balance_slk),
        parse_slk_string(bbs_ui_slk), parse_slk_string(bbs_ability_slk) } };
    gameClient_t *client = &game.clients[BBS_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(BBS_CELLS, BBS_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -BBS_HALF, -BBS_HALF }, .max = { BBS_HALF, BBS_HALF }));
    f.old[0] = G_SetSLKRows("UnitData", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitBalance", f.rows[1]);
    f.old[2] = G_SetSLKRows("UnitUI", f.rows[2]);
    f.old[3] = G_SetSLKRows("AbilityData", f.rows[3]);
    bbs_old_access = gi.AccessAsset;
    gi.AccessAsset = bbs_access_asset;
    client->ps.number = BBS_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = BBS_GOLD;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = BBS_GOLD;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    G_BotClearHarvest(f.player);
    return f;
}

static void bbs_restore(bbsFix_t f) {
    G_BotStop(BBS_PLAYER);
    reset_entities();
    gi.AccessAsset = bbs_old_access;
    G_SetSLKRows("AbilityData", f.old[3]);
    G_SetSLKRows("UnitUI", f.old[2]);
    G_SetSLKRows("UnitBalance", f.old[1]);
    G_SetSLKRows("UnitData", f.old[0]);
    FOR_LOOP(i, 4) free_slk_rows(f.rows[i]);
    setup_test_world();
}

/* A live unit; a structure gets its path texture, as unit_create gives it. */
static edict_t *bbs_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 270.0f; unit->svflags |= SVF_MONSTER;
    if (G_UnitIsBuilding(class_id)) unit->pathtex = M_LoadPathTex(G_UnitData(class_id)->pathingTexture);
    return unit;
}

/* Translate the whole town by y. The mine offset and the five Peasants' positions are relative to the hall. */
static void bbs_layout(float mx, float my, float y) {
    float const len = sqrtf(mx * mx + my * my), ux = mx / len, uy = my / len;
    edict_t *hall = bbs_unit(BBS_HALL, 0, y, BBS_PLAYER), *mine = bbs_unit(BBS_MINE, mx, y + my, PLAYER_NEUTRAL_PASSIVE);
    hall->data.UnitBalance = &bbs_hall_balance;
    mine->data.UnitAbilities = &bbs_mine_abilities; mine->resources = 100000;
    FOR_LOOP(i, BBS_PEASANTS) {
        float const o = 48.0f * ((float)i - 2.0f);
        bbs_unit(BBS_PEASANT, ux * 320 + uy * o, y + uy * 320 - ux * o, BBS_PLAYER)->data.UnitProfile = &bbs_peasant_profile;
    }
}

static void bbs_town(float mx, float my) { bbs_layout(mx, my, 0); }

/* One SetProduce request: where the build order went. The order is then carried out at once, so the next request
 * sees the structure standing, as 1.29.2's next one saw it started. */
static vec2_t bbs_produce(bbsFix_t f, uint32_t class_id) {
    vec2_t at = MAKE(vec2_t, NAN, NAN);
    T_ASSERT(G_BotProduce(f.player, 1, class_id, -1));
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == BBS_PLAYER && ent->orders && ent->orders->build_project == class_id) {
        edict_t *preview = ent->orders->build_preview;
        at = preview ? preview->s.origin2 : at;
        if (preview) G_FreeEdict(preview);
        if (ent->goalentity) G_FreeEdict(ent->goalentity);
        ent->orders->build_preview = NULL; ent->orders->build_project = 0;
        ent->goalentity = NULL;
        ent->currentmove = NULL;
        break;
    }
    bbs_unit(class_id, at.x, at.y, BBS_PLAYER);
    return at;
}

#define BBS_SEQUENCE(f, class_id, sites) FOR_LOOP(i_, sizeof(sites) / sizeof(*(sites))) { \
    vec2_t const at_ = bbs_produce(f, class_id); \
    T_FEQ(at_.x, (sites)[i_].x, BBS_EPS); T_FEQ(at_.y, (sites)[i_].y, BBS_EPS); \
}

/* The hall is at (0, block.y). A nonzero block.x adds a finished Farm on the same row. */
void test_first_farm(vec2_t mine, vec2_t block, vec2_t want) {
    bbsFix_t f = bbs_install();
    bbs_layout(mine.x, mine.y - block.y, block.y);
    if (block.x) bbs_unit(BBS_FARM, block.x, block.y, BBS_PLAYER);
    vec2_t at = bbs_produce(f, BBS_FARM);
    T_FEQ(at.x, want.x, BBS_EPS);
    T_FEQ(at.y, want.y, BBS_EPS);
    bbs_restore(f);
}

/* The first PLACED Farms already stand when the computer begins its search. */
void test_farm_orders(vec2_t const *sites, testFarms_t run) {
    bbsFix_t f = bbs_install();
    bbs_town(512, 576);
    FOR_LOOP(i, run.placed) bbs_unit(BBS_FARM, sites[i].x, sites[i].y, BBS_PLAYER);
    if (run.spot) G_BotShiftTownSpot(f.player, run.spot->x, run.spot->y);
    for (uint32_t i = run.placed; i < run.count; i++) {
        vec2_t at = bbs_produce(f, BBS_FARM);
        T_FEQ(at.x, sites[i].x, BBS_EPS);
        T_FEQ(at.y, sites[i].y, BBS_EPS);
    }
    bbs_restore(f);
}

/* Shift the town well away from its hall and mine, leaving just the blocker beside the spot. */
void test_build_buffer(uint32_t id, uint32_t order, vec2_t const want[2]) {
    FOR_LOOP(i, 2) {
        bbsFix_t f = bbs_install();
        bbs_town(512, 576);
        /* CreateUnit moves the Altar to (±288,1824) before the order is issued. */
        edict_t *block = bbs_unit(id, i ? -256 : 256, 1792, BBS_PLAYER);
        WC3_SnapBuildPoint(&block->s.origin2, block->pathtex->width, block->pathtex->height);
        G_BotShiftTownSpot(f.player, 0, 1792);
        vec2_t const at = bbs_produce(f, order);
        T_FEQ(at.x, want[i].x, BBS_EPS);
        T_FEQ(at.y, want[i].y, BBS_EPS);
        bbs_restore(f);
    }
}

/* Restrict buildability to one 4x4 Farm footprint without changing walking routes. */
void test_only_farm(vec2_t const *sites, vec2_t want) {
    uint8_t cells[BBS_CELLS][BBS_CELLS];
    int32_t const x = (int32_t)((want.x + BBS_HALF) / WC3_BUILD_CELL);
    int32_t const y = (int32_t)((want.y + BBS_HALF) / WC3_BUILD_CELL);
    bbsFix_t f = bbs_install();
    memset(cells, WC3_PATH_UNBUILDABLE, sizeof(cells));
    for (int32_t j = y - 2; j < y + 2; j++) memset(&cells[j][x - 2], 0, 4);
    CM_SetupTestPathmap(BBS_CELLS, BBS_CELLS, &cells[0][0]);
    bbs_town(512, 576);
    FOR_LOOP(i, 6) bbs_unit(BBS_FARM, sites[i].x, sites[i].y, BBS_PLAYER);
    vec2_t const at = bbs_produce(f, BBS_FARM);
    T_FEQ(at.x, want.x, BBS_EPS);
    T_FEQ(at.y, want.y, BBS_EPS);
    bbs_restore(f);
}

/* fbB: the mine to the south-west. Farms go round the point halfway between the hall and the mine in square rings,
 * clear of both, 128 from each other on the right and above and 192 on the left and below. */
TEST(wc3_bot_build_site, farms_ring_the_point_between_hall_and_mine) {
    static vec2_t const sites[] = { { -576, 64 }, { -128, -576 }, { 128, -576 }, { -832, 320 }, { -576, 320 },
        { -128, -896 }, { 128, -896 }, { 384, -576 }, { 384, -896 }, { -1024, -960 }, { -768, -960 }, { -512, -960 } };
    bbsFix_t f = bbs_install();
    bbs_town(-640, -448);
    BBS_SEQUENCE(f, BBS_FARM, sites);
    bbs_restore(f);
}

/* fbBalt: an Altar's footprint is five 64-unit steps wide, so it stands 32 off a Farm's site toward the centre. */
TEST(wc3_bot_build_site, an_altar_stands_off_the_grid_toward_the_centre) {
    static vec2_t const sites[] = { { -544, 32 }, { -160, -544 }, { 288, -544 }, { -992, 480 }, { -544, 480 } };
    bbsFix_t f = bbs_install();
    bbs_town(-640, -448);
    BBS_SEQUENCE(f, BBS_ALTAR, sites);
    bbs_restore(f);
}

/* fbE: the mine to the east. A ring's bottom row comes before its top row, its left corner first. */
TEST(wc3_bot_build_site, the_bottom_row_comes_before_the_top_row) {
    static vec2_t const sites[] = { { 512, -512 }, { 768, -512 }, { -128, 512 }, { 128, 512 }, { 384, 512 },
        { 640, 512 }, { 896, 512 }, { -192, -576 }, { 64, -576 } };
    bbsFix_t f = bbs_install();
    bbs_town(768, 0);
    BBS_SEQUENCE(f, BBS_FARM, sites);
    bbs_restore(f);
}

/* fbFar, fbP3, fbP4 (#1513): with the centre between four grid sites, 1.29.2 took the one toward the hall first, and
 * broke every later tie between two sites at the same distance the same way. */
TEST(wc3_bot_build_site, a_centre_between_four_sites_leans_toward_the_hall) {
    static vec2_t const far[] = { { 768, -768 }, { 1024, -768 }, { 512, -512 }, { 768, -512 }, { 1024, -512 },
        { 512, -1088 }, { 768, -1088 }, { 1024, -1088 }, { 448, -832 }, { 1280, -768 } };
    static vec2_t const nw[] = { { -704, 704 }, { -960, 960 }, { -704, 960 }, { -448, 704 }, { -448, 960 } };
    static vec2_t const sw[] = { { -704, -704 }, { -960, -448 }, { -704, -448 }, { -448, -704 }, { -1024, -768 } };
    bbsFix_t f = bbs_install();
    bbs_town(1600, -1600);
    BBS_SEQUENCE(f, BBS_FARM, far);
    bbs_restore(f);
    f = bbs_install();
    bbs_town(-1472, 1472);
    BBS_SEQUENCE(f, BBS_FARM, nw);
    bbs_restore(f);
    f = bbs_install();
    bbs_town(-1472, -1472);
    BBS_SEQUENCE(f, BBS_FARM, sw);
    bbs_restore(f);
}

/* fbBparkN (#1480): a paused neutral Sheep on the first site. 1.29.2 passed that site and, with no Farm there to keep
 * clear of, took (-704,64) next. */
TEST(wc3_bot_build_site, a_neutral_unit_on_a_site_keeps_the_farm_off_it) {
    static vec2_t const sites[] = { { -128, -576 }, { -704, 64 }, { 128, -576 }, { -832, 320 }, { -576, 320 } };
    bbsFix_t f = bbs_install();
    bbs_town(-640, -448);
    bbs_unit(BBS_PEASANT, -576, 64, PLAYER_NEUTRAL_PASSIVE)->collision = 8.0f;
    BBS_SEQUENCE(f, BBS_FARM, sites);
    bbs_restore(f);
}

/* fbBparkM: a Footman of the computer's own on the first site does not keep its search off it. 1.29.2 built the Farm
 * there at 1.5 s; foM: the Footman is ordered off the footprint when the order is taken. */
TEST(wc3_bot_build_site, its_own_unit_on_a_site_does_not) {
    static vec2_t const sites[] = { { -576, 64 } };
    bbsFix_t f = bbs_install();
    bbs_town(-640, -448);
    bbs_unit(BBS_PEASANT, -576, 64, BBS_PLAYER)->movetype = MOVETYPE_STEP; /* walks, as SP_monster_unit makes it */
    BBS_SEQUENCE(f, BBS_FARM, sites);
    bbs_restore(f);
}

/* foP, foM (#1512): IssueBuildOrderById for a Farm on a Footman of the builder's own. 1.29.2 took the order over a
 * Footman that walks and refused it, false, over a paused one. */
TEST(wc3_bot_build_site, a_paused_own_unit_refuses_a_build_order) {
    vec2_t const at = { -576, 64 };
    bbsFix_t f = bbs_install();
    edict_t *peasant = bbs_unit(BBS_PEASANT, -272, -80, BBS_PLAYER), *foot = bbs_unit(BBS_PEASANT, -576, 64, BBS_PLAYER);
    peasant->data.UnitProfile = &bbs_peasant_profile;
    peasant->movetype = foot->movetype = MOVETYPE_STEP;
    G_PauseUnit(foot, true);
    T_ASSERT(!G_IssueBuildOrder(peasant, BBS_FARM, &at));
    G_PauseUnit(foot, false);
    T_ASSERT(G_IssueBuildOrder(peasant, BBS_FARM, &at));
    bbs_restore(f);
}

/* fbBpark (#1512): a paused Footman of the computer's own on the first site. 1.29.2's AI asked for that site again
 * each second for 40 s, every order refused, and built nothing; the Peasants kept harvesting. Let go, the Footman is
 * shoved off and the Farm goes there. */
TEST(wc3_bot_build_site, a_paused_own_unit_holds_the_site) {
    static vec2_t const sites[] = { { -576, 64 } };
    bbsFix_t f = bbs_install();
    bbs_town(-640, -448);
    edict_t *foot = bbs_unit(BBS_PEASANT, -576, 64, BBS_PLAYER);
    foot->movetype = MOVETYPE_STEP;
    G_PauseUnit(foot, true);
    FOR_LOOP(i, 2) {
        T_ASSERT(!G_BotProduce(f.player, 1, BBS_FARM, -1));
        FILTER_EDICTS(ent, ent->inuse && ent->orders) T_EQ(ent->orders->build_project, 0u);
    }
    G_PauseUnit(foot, false);
    BBS_SEQUENCE(f, BBS_FARM, sites);
    bbs_restore(f);
}

/* The issued point orders since FROM: how many, all a Farm at AT by one unit. */
static uint32_t bbs_build_events(uint32_t from, vec2_t const *at) {
    uint32_t n = 0;
    edict_t const *by = NULL;
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER) continue;
        T_EQ((uint32_t)event->value, (uint32_t)BBS_FARM);
        T_ASSERT(event->has_point && Vector2_distance(&event->point, at) < BBS_EPS);
        T_ASSERT(!by || event->edict == by);
        by = event->edict, n++;
    }
    return n;
}

/* fbBpark, foP (#1522): 1.29.2's AI asked for the held site once for each of SetProduce's 12 Farms every second, and
 * EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER fired for each refused order, with the Farm's id and the site. A script's
 * refused IssueBuildOrderById fired none. */
TEST(wc3_bot_build_site, a_held_site_reports_each_refused_ai_order) {
    vec2_t const at = { -576, 64 };
    bbsFix_t f = bbs_install();
    uint32_t from;
    bbs_town(-640, -448);
    edict_t *foot = bbs_unit(BBS_PEASANT, at.x, at.y, BBS_PLAYER), *peasant = NULL;
    foot->movetype = MOVETYPE_STEP;
    G_PauseUnit(foot, true);
    from = level.events.write;
    T_ASSERT(!G_BotProduce(f.player, 12, BBS_FARM, -1));
    T_EQ(bbs_build_events(from, &at), 12u);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == BBS_PEASANT && ent != foot) peasant = ent;
    T_ASSERT(peasant != NULL);
    if (peasant) peasant->data.UnitProfile = &bbs_peasant_profile;
    from = level.events.write;
    T_ASSERT(!peasant || !G_IssueBuildOrder(peasant, BBS_FARM, &at));
    T_EQ(bbs_build_events(from, &at), 0u);
    bbs_restore(f);
}

/* fbE, fbBbar, fbBalt, fbFar (#1481): each Farm order went to the newest free Peasant, the five in turn from the last
 * made to the first. A builder here leaves with its order, as 1.29.2's went off to build. */
TEST(wc3_bot_build_site, the_newest_free_peasant_builds) {
    edict_t *made[BBS_PEASANTS];
    uint32_t n = 0;
    bbsFix_t f = bbs_install();
    bbs_town(768, 0);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == BBS_PEASANT) if (n < BBS_PEASANTS) made[n++] = ent;
    T_EQ(n, (uint32_t)BBS_PEASANTS);
    FOR_LOOP(i, n) {
        edict_t *builder = NULL;
        T_ASSERT(G_BotProduce(f.player, 1, BBS_FARM, -1));
        FILTER_EDICTS(ent, ent->inuse && ent->orders && ent->orders->build_project == BBS_FARM) builder = ent;
        T_EQ(builder, made[n - 1 - i]);
        if (!builder) break;
        if (builder->orders->build_preview) G_FreeEdict(builder->orders->build_preview);
        if (builder->goalentity) G_FreeEdict(builder->goalentity);
        G_FreeEdict(builder);
    }
    bbs_restore(f);
}

/* Five Peasants on the inner edge of a thick fence can walk to the yard inside and to none of the town's sites. Where
 * each of them would start from was looked up again at every site, every time in a new copy of the path map with all
 * units in it: twelve computers on Emerald Gardens stood still for up to eight seconds at a time. */
TEST(wc3_bot_build_site, a_crew_without_a_way_is_looked_up_once) {
    static uint8_t cells[BBS_CELLS][BBS_CELLS];
    bbsFix_t f = bbs_install();
    uint32_t row = 0;
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(y, 16) FOR_LOOP(x, 16) /* the map's corner, the yard in its middle */
        if (x < 6 || x > 9 || y < 6 || y > 9) cells[y][x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(BBS_CELLS, BBS_CELLS, &cells[0][0]);
    bbs_town(512, 576);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == BBS_PEASANT)
        ent->s.origin2 = MAKE(vec2_t, -BBS_HALF + 5.5f * WC3_BUILD_CELL, -BBS_HALF + (6 + 0.8f * row++) * WC3_BUILD_CELL);
    T_EQ(row, (uint32_t)BBS_PEASANTS);
    CM_ResetTestPathPerfStats();
    T_ASSERT(!G_BotProduce(f.player, 1, BBS_FARM, -1));
    T_EQ(CM_GetTestPathPerfStats().unit_stamps, 1u);
    bbs_restore(f);
}
#endif
