#ifdef BZ_TESTS
#include "t_utils.h"

void build_menu_selectlocation(edict_t *ent, uint32_t building_id);

static uint32_t const bsel_type = MAKEFOURCC('h','b','a','r');

static edict_t *bsel_start(void) {
    setup_test_world();
    edict_t *player = &g_edicts[0];
    player->inuse = player->client->connected = true;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2000;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return player;
}

static edict_t *bsel_worker(float x) {
    static UnitProfile_t const profile = { .builds = "hbar" };
    edict_t *unit = alloc_test_unit(FS_SLKKey("hpea"), x, -400);
    unit->data.UnitProfile = &profile;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    G_SelectEntity(&game.clients[0], unit);
    return unit;
}

/* The site replaces the movable ghost. Its very first frame must face the same way, even with orientInterp. */
TEST(wc3_build_selection, placed_indicator_starts_at_cursor_angle) {
    edict_t *player = bsel_start(), *worker = bsel_worker(0);
    entityState_t cursor = {0};
    FillUnitData(&cursor, bsel_type, "stand");
    T_FEQ(cursor.angle, -M_PI / 2, 0.001f);
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "64", "64" });
    edict_t *site = worker->orders->build_preview;
    T_NOT_NULL(site);
    if (!site) return;
    T_FEQ(site->s.angle, cursor.angle, 0.001f);
    T_FEQ(site->s.angle, site->facing, 0.001f);
    level.time += FRAMETIME;
    M_RunFacings();
    T_FEQ(site->s.angle, cursor.angle, 0.001f);
}

/* A Town Hall's blue-only perimeter extends two cells beyond the collision circle. The client
 * has terrain alone, so the snapshot needs the footprint even on the first frame of construction. */
TEST(wc3_build_selection, live_building_publishes_footprint_until_death) {
    bsel_start();
    edict_t *hall = alloc_test_unit(FS_SLKKey("htow"), 0, 0);
    hall->svflags |= SVF_MONSTER;
    hall->s.flags |= EF_BUILDING;
    hall->s.collision = 192;
    hall->pathtex = gi.MemAlloc(sizeof(pathTex_t) + 16 * 16 * sizeof(color32_t));
    hall->pathtex->width = hall->pathtex->height = 16;
    FOR_LOOP(i, 256) hall->pathtex->map[i].r = 255;
    entityState_t state = hall->s;
    globals.CustomizeEntity(0, hall, &state);
    T_EQ(state.pathing_width, 16);
    T_EQ(state.pathing_height, 16);
    hall->svflags |= SVF_DEADMONSTER;
    state = hall->s;
    globals.CustomizeEntity(0, hall, &state);
    T_EQ(state.pathing_width, 0);
    T_EQ(state.pathing_height, 0);
    T_FEQ(state.collision, 0, 0.001f);
    gi.MemFree(hall->pathtex);
    hall->pathtex = NULL;
}

/* Retail sent the closest of three Peasants first, even when it had the highest unit number. */
TEST(wc3_build_selection, nearest_available_worker_of_the_paying_owner) {
    edict_t *player = bsel_start(), *first = bsel_worker(400), *next = bsel_worker(-400);
    edict_t *ally = bsel_worker(-448);
    ally->s.player = 1;
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    level.alliances[1][0] |= 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    T_ASSERT(G_UnitCanSpendResources(player->client, ally));
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-448", "64", "queue" });
    T_EQ(next->orders->build_project, bsel_type);
    T_EQ(first->orders->build_project, 0);
    T_EQ(ally->orders->build_project, 0);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2000 - G_UnitBalance(bsel_type)->goldCost);
}

/* Both sites are nearer the first worker. An unassigned builder takes the second one before
 * either worker needs a queue. Only the two accepted sites cost resources. */
TEST(wc3_build_selection, shift_sites_go_to_available_workers) {
    edict_t *player = bsel_start(), *first = bsel_worker(-400), *next = bsel_worker(400);
    edict_t *other = bsel_worker(-300);
    other->data.UnitProfile = &(UnitProfile_t){ .builds = "hhou" };
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-448", "64", "queue" });
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-256", "512", "queue" });
    T_EQ(first->orders->build_project, bsel_type);
    T_EQ(next->orders->build_project, bsel_type);
    T_EQ(other->orders->build_project, 0);
    T_EQ(G_UnitQueuedOrderCount(first), 0);
    T_EQ(G_UnitQueuedOrderCount(next), 0);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2000 - 2 * G_UnitBalance(bsel_type)->goldCost);
    G_ClientCommand(player, 1, (cstring_t[]){ "orderqueuerelease" });
    T_NOT_NULL(first->orders->build_preview);
    T_NOT_NULL(next->orders->build_preview);
}

/* A second ordinary placement should leave the first job intact when another worker is free. */
TEST(wc3_build_selection, consecutive_clicks_retain_the_first_site) {
    edict_t *player = bsel_start(), *first = bsel_worker(-400), *next = bsel_worker(400);
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "-448", "64" });
    T_NOT_NULL(first->orders->build_preview);
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "-256", "512" });
    T_EQ(next->orders->build_project, bsel_type);
    T_NOT_NULL(first->orders->build_preview);
    if (first->orders->build_preview) T_FEQ(first->orders->build_preview->s.origin.x, -448, 0.01f);
    T_EQ(G_GetMainSelectedUnit(player->client), first);
}

/* A group already walking together still has two builders available for two ordinary clicks. */
TEST(wc3_build_selection, moving_group_distributes_builds) {
    edict_t *player = bsel_start(), *first = bsel_worker(-400), *next = bsel_worker(400);
    vec2_t point = { 0, 0 };
    T_ASSERT(G_IssueUnitPointOrder(first, "move", &point, false, 0, 0.0f));
    T_ASSERT(G_IssueUnitPointOrder(next, "move", &point, false, 0, 0.0f));
    T_ASSERT(G_UnitHasActiveOrder(first) && G_UnitHasActiveOrder(next));
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "-448", "64" });
    T_EQ(first->orders->build_project, bsel_type);
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "-256", "512" });
    T_EQ(next->orders->build_project, bsel_type);
    T_EQ(first->orders->build_project, bsel_type);
}

/* Once both workers are busy, additional Shift clicks keep their ordinary prepaid queues. */
TEST(wc3_build_selection, overflow_orders_can_be_cancelled_independently) {
    edict_t *player = bsel_start(), *first = bsel_worker(-400), *next = bsel_worker(400);
    int const cost = G_UnitBalance(bsel_type)->goldCost;
    build_menu_selectlocation(player, bsel_type);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-448", "64", "queue" });
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "448", "64", "queue" });
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-448", "512", "queue" });
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "-64", "512", "queue" });
    T_EQ(G_UnitQueuedOrderCount(first), 1);
    T_EQ(G_UnitQueuedOrderCount(next), 1);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2000 - 4 * cost);
    G_ClearUnitOrderQueue(first);
    T_EQ(G_UnitQueuedOrderCount(next), 1);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2000 - 3 * cost);
}
#endif
