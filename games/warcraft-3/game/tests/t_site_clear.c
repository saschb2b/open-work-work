#ifdef BZ_TESTS

/* Own units on the place of a building leave as the order for it is given (#3210). Retail 1.29.2
 * (tools/parity/probes/input-site-clear.j and input-site-busy.j): each gets a Move order over the side it stands nearest
 * to, 160 to 192 past the footprint's edge, its other coordinate 0 to 32 further. A busy one takes its order up again
 * where the Move ends, with that order's event. One already on a Move order goes on. Ours stood there until the worker
 * came and were pushed aside. */

#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/site_clear.h"

#define SITEC_START 1000u // milliseconds; level.time when every test begins
#define SITEC_CELLS 4u // pathing cells; the side of the building's solid footprint
#define SITEC_HALF 64.0f // world units; from the middle of that footprint to its edge
#define SITEC_HOUSE MAKEFOURCC('h','b','a','r')

static char const sitec_data[] =
    "ID;PWXL;N;EBB;Y4;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"hbar\"\nC;Y2;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"foot\"\nC;Y4;X1;K\"hpea\"\nC;Y4;X2;K\"foot\"\nE\n";
static UnitProfile_t sitec_builds = { .builds = "hbar" };
static slkTestData_t *sitec_rows, *sitec_old;
static __typeof__(gi.AccessAsset) sitec_access;
static vec2_t const sitec_site = { 64.0f, 64.0f };

/* Serves the footprint: a 24-bit TGA of solid texels (red and blue). Every other file is the fixture archive's. */
static bool sitec_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_READ || !io || !path || strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga"))
        return sitec_access(path, mode, io);
    uint8_t *tga = calloc(1, 18 + SITEC_CELLS * SITEC_CELLS * 3);
    tga[2] = 2, tga[12] = SITEC_CELLS, tga[14] = SITEC_CELLS, tga[16] = 24;
    memset(tga + 18, 255, SITEC_CELLS * SITEC_CELLS * 3);
    return *io = (gameAssetIO_t){ .bytes = tga, .size = 18 + SITEC_CELLS * SITEC_CELLS * 3 }, true;
}

static edict_t *sitec_unit(uint32_t class_id, uint32_t player, float dx, float dy) {
    edict_t *unit = alloc_test_unit(class_id, sitec_site.x + dx, sitec_site.y + dy);
    unit->svflags |= SVF_MONSTER; unit->s.player = player; unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->targtype = TARG_GROUND;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->data.UnitProfile = &sitec_builds;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

/* A flat map with player 0's worker 600 east of the place. */
static edict_t *sitec_begin(void) {
    player_t *ps = &game.clients[0].ps;
    sitec_rows = parse_slk_string(sitec_data), sitec_old = G_SetSLKRows("UnitData", sitec_rows);
    sitec_access = gi.AccessAsset, gi.AccessAsset = sitec_access_asset;
    reset_entities(); setup_test_world(); level.time = SITEC_START;
    ps->stats[PLAYERSTATE_RESOURCE_GOLD] = ps->stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    ps->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return sitec_unit(MAKEFOURCC('h','p','e','a'), 0, 600.0f, 0.0f);
}

static void sitec_end(void) {
    reset_entities();
    gi.AccessAsset = sitec_access;
    G_SetSLKRows("UnitData", sitec_old), free_slk_rows(sitec_rows);
}

static void sitec_run(uint32_t frames) { FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

/* The unit was sent to `x`, `y` beside the place, give or take the random part of 1.29.2's point. */
#define SITEC_SENT(unit, px, py) do { \
    vec2_t sent_; \
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move")); \
    T_ASSERT(G_GetIssuedOrderPoint(unit, &sent_)); \
    T_FEQ(sent_.x, sitec_site.x + (px), 16.0f); T_FEQ(sent_.y, sitec_site.y + (py), 16.0f); \
} while (0)

TEST(wc3_site_clear, a_build_order_sends_own_idle_units_off_at_once) {
    edict_t *worker = sitec_begin();
    edict_t *middle = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 0.0f, 0.0f);
    edict_t *west = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, -48.0f, 16.0f);
    edict_t *south = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 10.0f, -50.0f);
    edict_t *beside = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 100.0f, 0.0f);
    T_ASSERT(G_IssueBuildOrder(worker, SITEC_HOUSE, &sitec_site));
    SITEC_SENT(middle, 16.0f, SITEC_HALF + 176.0f);
    SITEC_SENT(west, -SITEC_HALF - 176.0f, 32.0f);
    SITEC_SENT(south, 26.0f, -SITEC_HALF - 176.0f);
    T_EQ(G_GetCurrentOrderId(beside), 0u);
    sitec_run(30);
    T_EQ(G_GetCurrentOrderId(middle), 0u);
    sitec_end();
}

TEST(wc3_site_clear, others_stay) {
    edict_t *worker = sitec_begin();
    edict_t *enemy = sitec_unit(MAKEFOURCC('h','f','o','o'), 1, 0.0f, 0.0f);
    edict_t *bird = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 0.0f, 30.0f);
    edict_t *moving = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 10.0f, 0.0f);
    vec2_t const away = { sitec_site.x + 600.0f, sitec_site.y };
    vec2_t sent;
    bird->aiflags |= AI_FLYING;
    T_ASSERT(unit_issueorder(moving, "move", &away));
    G_ClearSite(worker, SITEC_HOUSE, &sitec_site);
    T_EQ(G_GetCurrentOrderId(enemy), 0u);
    T_EQ(G_GetCurrentOrderId(bird), 0u);
    T_ASSERT(G_GetIssuedOrderPoint(moving, &sent));
    T_FEQ(sent.x, away.x, 0.01f);
    sitec_end();
}

TEST(wc3_site_clear, a_busy_unit_takes_its_order_up_again) {
    edict_t *worker = sitec_begin();
    edict_t *foot = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 10.0f, 30.0f);
    vec2_t const north = { sitec_site.x, sitec_site.y + 600.0f }, east = { sitec_site.x + 600.0f, sitec_site.y + 600.0f };
    vec2_t point;
    T_ASSERT(unit_issueorder(foot, "attack", &north));
    T_ASSERT(G_IssueUnitPointOrder(foot, "move", &east, true, 0, 0.0f)); /* Shift: waits behind it */
    G_ClearSite(worker, SITEC_HOUSE, &sitec_site);
    SITEC_SENT(foot, 26.0f, SITEC_HALF + 176.0f);
    T_EQ(G_UnitQueuedOrderCount(foot), 2u);
    for (uint32_t i = 0; i < 60 && G_GetCurrentOrderId(foot) == G_OrderId("move"); i++) sitec_run(1);
    T_EQ(G_GetCurrentOrderId(foot), G_OrderId("attack"));
    T_ASSERT(G_GetIssuedOrderPoint(foot, &point));
    T_FEQ(point.x, north.x, 0.01f); T_FEQ(point.y, north.y, 0.01f);
    T_EQ(G_UnitQueuedOrderCount(foot), 1u);
    sitec_end();
}

TEST(wc3_site_clear, a_patrol_goes_on_between_its_points) {
    edict_t *worker = sitec_begin();
    edict_t *foot = sitec_unit(MAKEFOURCC('h','f','o','o'), 0, 10.0f, 30.0f);
    vec2_t const from = foot->s.origin2, north = { sitec_site.x, sitec_site.y + 600.0f };
    T_ASSERT(unit_issueorder(foot, "patrol", &north));
    G_ClearSite(worker, SITEC_HOUSE, &sitec_site);
    T_EQ(G_GetCurrentOrderId(foot), G_OrderId("move"));
    for (uint32_t i = 0; i < 60 && !foot->orders->patrol_a; i++) sitec_run(1);
    T_NOT_NULL(foot->orders->patrol_a);
    if (foot->orders->patrol_a) T_FEQ(foot->orders->patrol_a->s.origin2.y, from.y, 0.01f);
    if (foot->orders->patrol_b) T_FEQ(foot->orders->patrol_b->s.origin2.y, north.y, 0.01f);
    T_EQ(G_ScriptCurrentOrderId(foot), 851991u); /* "patrolling", as before */
    sitec_end();
}

TEST(wc3_site_clear, a_builder_on_the_way_keeps_its_own_building) {
    edict_t *worker = sitec_begin();
    edict_t *other = sitec_unit(MAKEFOURCC('h','p','e','a'), 0, 10.0f, 30.0f);
    vec2_t const north = { sitec_site.x, sitec_site.y + 512.0f };
    int32_t const gold = game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    int32_t const cost = G_UnitBalance(SITEC_HOUSE)->goldCost;
    vec2_t point;
    T_ASSERT(G_IssueBuildOrder(other, SITEC_HOUSE, &north));
    T_ASSERT(G_IssueBuildOrder(worker, SITEC_HOUSE, &sitec_site));
    T_EQ(G_GetCurrentOrderId(other), G_OrderId("move"));
    for (uint32_t i = 0; i < 60 && G_GetCurrentOrderId(other) == G_OrderId("move"); i++) sitec_run(1);
    T_EQ(G_GetCurrentOrderId(other), SITEC_HOUSE);
    T_ASSERT(G_GetIssuedOrderPoint(other, &point));
    T_FEQ(point.y, north.y, 0.01f);
    T_EQ((int32_t)game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold - 2 * cost); /* each paid once */
    sitec_end();
}

#endif
