#ifdef BZ_TESTS
#include "t_utils.h"
#include "../player/selectable.h"
#include "../units/building_upgrade.h"

void build_menu_selectlocation(edict_t *ent, uint32_t building_id);
void G_UpdateClientSelections(void);
void G_UpdateClientCommandCards(void);

static uint32_t const shb_farm = MAKEFOURCC('h', 'h', 'o', 'u');
static uint32_t const shb_barracks = MAKEFOURCC('h', 'b', 'a', 'r');
static uint32_t const shb_burrow = MAKEFOURCC('o', 't', 'r', 'b');
static uint32_t const shb_moonwell = MAKEFOURCC('o', 't', 'r', 'b');
static uint32_t const shb_aow = MAKEFOURCC('h', 't', 'o', 'w');
static uint32_t const shb_ziggurat = MAKEFOURCC('o', 't', 'r', 'b');

static char const shb_balance_slk[] =
    "C;Y1;X1;K\"unitBalanceID\"\n"
    "C;Y1;X2;K\"goldcost\"\nC;Y1;X3;K\"lumbercost\"\n"
    "C;Y1;X4;K\"realHP\"\nC;Y1;X5;K\"bldtm\"\n"
    "C;Y1;X6;K\"fused\"\nC;Y1;X7;K\"fmade\"\n"
    "C;Y1;X8;K\"isbldg\"\nC;Y1;X9;K\"type\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K80\nC;Y2;X3;K20\nC;Y2;X4;K500\nC;Y2;X5;K60\nC;Y2;X6;K0\nC;Y2;X7;K6\nC;Y2;X8;K1\nC;Y2;X9;K\"_\"\n"
    "C;Y3;X1;K\"hbar\"\nC;Y3;X2;K160\nC;Y3;X3;K60\nC;Y3;X4;K1500\nC;Y3;X5;K60\nC;Y3;X6;K0\nC;Y3;X7;K0\nC;Y3;X8;K1\nC;Y3;X9;K\"_\"\n"
    "C;Y4;X1;K\"otrb\"\nC;Y4;X2;K160\nC;Y4;X3;K40\nC;Y4;X4;K600\nC;Y4;X5;K60\nC;Y4;X6;K0\nC;Y4;X7;K10\nC;Y4;X8;K1\nC;Y4;X9;K\"_\"\n"
    "C;Y5;X1;K\"htow\"\nC;Y5;X2;K150\nC;Y5;X3;K60\nC;Y5;X4;K900\nC;Y5;X5;K60\nC;Y5;X6;K0\nC;Y5;X7;K0\nC;Y5;X8;K1\nC;Y5;X9;K\"ancient\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K135\nC;Y6;X3;K0\nC;Y6;X4;K420\nC;Y6;X5;K20\nC;Y6;X6;K2\nC;Y6;X7;K0\nC;Y6;X8;K0\nC;Y6;X9;K\"_\"\n"
    "C;Y7;X1;K\"hpea\"\nC;Y7;X2;K75\nC;Y7;X3;K0\nC;Y7;X4;K220\nC;Y7;X5;K15\nC;Y7;X6;K1\nC;Y7;X7;K0\nC;Y7;X8;K0\nC;Y7;X9;K\"peon\"\n"
    "C;Y8;X1;K\"opeo\"\nC;Y8;X2;K75\nC;Y8;X3;K0\nC;Y8;X4;K250\nC;Y8;X5;K15\nC;Y8;X6;K1\nC;Y8;X7;K0\nC;Y8;X8;K0\nC;Y8;X9;K\"peon\"\nE\n";

typedef struct {
    edict_t *player;
    slkTestData_t *rows;
    slkTestData_t *old_rows;
} shbFixture_t;

static shbFixture_t shb_begin(void) {
    shbFixture_t fx = { 0 };
    setup_test_world();
    fx.rows = parse_slk_string(shb_balance_slk);
    fx.old_rows = G_SetSLKRows("UnitBalance", fx.rows);
    fx.player = &g_edicts[0];
    fx.player->inuse = fx.player->client->connected = true;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return fx;
}

static void shb_end(shbFixture_t *fx) {
    G_SetSLKRows("UnitBalance", fx->old_rows);
    free_slk_rows(fx->rows);
}

static edict_t *shb_spawn_worker(uint32_t unit_id, cstring_t race, cstring_t builds,
                                 UnitData_t *data_storage, UnitProfile_t *profile_storage,
                                 float x, float y) {
    edict_t *worker = alloc_test_unit(unit_id, x, y);
    *data_storage = *worker->data.UnitData;
    data_storage->race = race;
    worker->data.UnitData = data_storage;
    memset(profile_storage, 0, sizeof(*profile_storage));
    profile_storage->builds = builds;
    worker->data.UnitProfile = profile_storage;
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16.0f;
    worker->unitinfo.MoveSpeed = 220.0f;
    gi.LinkEntity(worker);
    G_SelectEntity(&game.clients[0], worker);
    return worker;
}

static void shb_step_frame(void) {
    level.time += FRAMETIME;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
    G_UpdateClientSelections();
    G_UpdateClientCommandCards();
}

static edict_t *shb_find_building(uint32_t building_id, edict_t const *skip) {
    FILTER_EDICTS(ent, ent->inuse && ent != skip && ent->class_id == building_id &&
                  G_GetConstruction(ent)) {
        return ent;
    }
    return NULL;
}

static void shb_wait_for_construction(uint32_t building_id, edict_t const *skip, edict_t **out_site) {
    *out_site = NULL;
    FOR_LOOP(i, 120) {
        shb_step_frame();
        *out_site = shb_find_building(building_id, skip);
        if (*out_site) break;
    }
}

/* Measured in 1.29.2 (#2768): an Orc Peon entering a Burrow stays selected, keeps Shift
 * placement armed, accepts a queued second Burrow while inside, and starts that queued
 * Burrow on completion instead of auto-harvesting a nearby Gold Mine. */
TEST(wc3_shift_build, orc_peon_keeps_selection_and_shift_placement_on_enter_and_executes_queued_second) {
    UnitData_t data;
    UnitProfile_t profile;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *peon = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_ORC, "otrb", &data, &profile, 0.0f, 0.0f);
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n', 'g', 'o', 'l'), -320.0f, 0.0f);
    edict_t *burrow1 = NULL, *burrow2 = NULL;
    int32_t const cost = G_UnitBalance(shb_burrow)->goldCost;

    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->svflags |= SVF_MONSTER;
    mine->s.flags |= EF_BUILDING | EF_RESOURCE_SOURCE;
    mine->resources = 12500;
    gi.LinkEntity(mine);

    build_menu_selectlocation(player, shb_burrow);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_ASSERT(player->client->menu.order_queue_chained);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - cost);

    shb_wait_for_construction(shb_burrow, NULL, &burrow1);
    T_NOT_NULL(burrow1);
    if (!burrow1) { shb_end(&fx); return; }
    FOR_LOOP(i, 3) shb_step_frame();

    T_ASSERT(peon->s.renderfx & RF_HIDDEN);
    T_ASSERT(G_UnitCanBeSelected(player->client, peon));
    T_ASSERT(G_IsEntitySelected(player->client, peon));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(player->client->menu.build_project, shb_burrow);
    T_ASSERT(player->client->menu.order_queue_chained);

    /* Shift-click site 2 while Peon is inside Burrow 1. */
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "384", "64", "queue" });
    T_EQ(G_UnitQueuedOrderCount(peon), 1);
    T_EQ(player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 2 * cost);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    /* Releasing Shift clears placement overlay without dropping the queued Burrow. */
    G_ClientCommand(player, 1, (cstring_t[]){ "orderqueuerelease" });
    T_NULL(player->client->menu.on_location_selected);
    T_EQ(player->client->menu.build_project, 0);
    T_ASSERT(G_IsEntitySelected(player->client, peon));
    T_EQ(G_UnitQueuedOrderCount(peon), 1);

    /* Completing Burrow 1 must start the queued Burrow 2, not auto-harvest the Gold Mine. */
    G_CompleteConstruction(burrow1);
    T_ASSERT(!(peon->s.renderfx & RF_HIDDEN));
    T_EQ(peon->orders->build_project, shb_burrow);
    T_EQ(G_UnitQueuedOrderCount(peon), 0);

    shb_wait_for_construction(shb_burrow, burrow1, &burrow2);
    T_NOT_NULL(burrow2);
    shb_end(&fx);
}

/* Measured in 1.29.2 (#2768): with two Orc Peons selected, Peon 1 entering Burrow 1 keeps
 * both Peons selected and Shift placement active; the next Shift click dispatches Peon 2. */
TEST(wc3_shift_build, orc_two_peons_shift_placement_sends_second_idle_peon_after_first_enters) {
    UnitData_t d1, d2;
    UnitProfile_t p1, p2;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *peon1 = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_ORC, "otrb", &d1, &p1, 0.0f, 0.0f);
    edict_t *peon2 = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_ORC, "otrb", &d2, &p2, 0.0f, -128.0f);
    edict_t *burrow1 = NULL;

    build_menu_selectlocation(player, shb_burrow);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    shb_wait_for_construction(shb_burrow, NULL, &burrow1);
    T_NOT_NULL(burrow1);
    if (!burrow1) { shb_end(&fx); return; }
    FOR_LOOP(i, 3) shb_step_frame();

    T_ASSERT(G_IsEntitySelected(player->client, peon1));
    T_ASSERT(G_IsEntitySelected(player->client, peon2));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    G_ClientCommand(player, 4, (cstring_t[]){ "point", "384", "64", "queue" });
    T_EQ(peon2->orders->build_project, shb_burrow);
    T_EQ(G_UnitQueuedOrderCount(peon1), 0);
    T_EQ(G_UnitQueuedOrderCount(peon2), 0);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    shb_end(&fx);
}

/* Measured in 1.29.2 (#2768): a Night Elf Wisp entering a non-Ancient Moon Well stays
 * selected, keeps Shift placement armed, and queues a second Moon Well while inside. */
TEST(wc3_shift_build, night_elf_non_ancient_wisp_keeps_selection_and_shift_placement) {
    UnitData_t data;
    UnitProfile_t profile;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *wisp = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_NIGHTELF, "otrb", &data, &profile, 0.0f, 0.0f);
    edict_t *well1 = NULL;

    build_menu_selectlocation(player, shb_moonwell);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    shb_wait_for_construction(shb_moonwell, NULL, &well1);
    T_NOT_NULL(well1);
    if (!well1) { shb_end(&fx); return; }
    FOR_LOOP(i, 3) shb_step_frame();

    T_ASSERT(!G_GetConstruction(well1)->consumes_worker);
    T_ASSERT(G_IsEntitySelected(player->client, wisp));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    G_ClientCommand(player, 4, (cstring_t[]){ "point", "384", "64", "queue" });
    T_EQ(G_UnitQueuedOrderCount(wisp), 1);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    G_CompleteConstruction(well1);
    T_EQ(wisp->orders->build_project, shb_moonwell);
    T_EQ(G_UnitQueuedOrderCount(wisp), 0);
    shb_end(&fx);
}

/* Measured in 1.29.2 (#2768): a Night Elf Wisp entering a consuming Ancient (Ancient of War)
 * is deselected and exits Shift placement mode, both solo and when a second Wisp is selected. */
TEST(wc3_shift_build, night_elf_consuming_ancient_deselects_wisp_and_exits_placement) {
    UnitData_t d1, d2;
    UnitProfile_t p1, p2;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *wisp1 = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_NIGHTELF, "htow", &d1, &p1, 0.0f, 0.0f);
    edict_t *wisp2 = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_NIGHTELF, "htow", &d2, &p2, 0.0f, -128.0f);
    edict_t *aow = NULL;

    build_menu_selectlocation(player, shb_aow);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    shb_wait_for_construction(shb_aow, NULL, &aow);
    T_NOT_NULL(aow);
    if (!aow) { shb_end(&fx); return; }
    FOR_LOOP(i, 3) shb_step_frame();

    T_ASSERT(G_GetConstruction(aow)->consumes_worker);
    T_ASSERT(!G_UnitCanBeSelected(player->client, wisp1));
    T_ASSERT(!G_IsEntitySelected(player->client, wisp1));
    T_ASSERT(G_IsEntitySelected(player->client, wisp2));
    T_NULL(player->client->menu.on_location_selected);
    T_EQ(player->client->menu.build_project, 0);
    shb_end(&fx);
}

/* Measured in 1.29.2 (#2768): Human Peasant and Undead Acolyte keep Shift placement armed
 * after starting construction; Undead summon release must not cancel a second build order. */
TEST(wc3_shift_build, human_and_undead_keep_shift_placement_across_construction_start) {
    UnitData_t hd, ud;
    UnitProfile_t hp, up;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *peasant = shb_spawn_worker(MAKEFOURCC('h', 'p', 'e', 'a'), STR_HUMAN, "hhou", &hd, &hp, 0.0f, 0.0f);
    edict_t *farm1 = NULL;

    build_menu_selectlocation(player, shb_farm);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    shb_wait_for_construction(shb_farm, NULL, &farm1);
    T_NOT_NULL(farm1);
    if (!farm1) { shb_end(&fx); return; }
    FOR_LOOP(i, 3) shb_step_frame();

    T_ASSERT(G_IsEntitySelected(player->client, peasant));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "320", "64", "queue" });
    T_EQ(G_UnitQueuedOrderCount(peasant), 1);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    /* Undead Acolyte on blight: Shift-clicking Ziggurat 2 during the summon window queues it,
     * and Ziggurat 1's summon-release timer launches Ziggurat 2 automatically. */
    G_ClientCommand(player, 1, (cstring_t[]){ "orderqueuerelease" });
    G_DeselectEntity(player->client, peasant);
    G_SetBlightRadius(&(vec2_t){ 512.0f, -320.0f }, 1200.0f, true);
    edict_t *acolyte = shb_spawn_worker(MAKEFOURCC('h', 'p', 'e', 'a'), STR_UNDEAD, "otrb", &ud, &up, 0.0f, -320.0f);
    edict_t *zig1 = NULL, *zig2 = NULL;

    acolyte->unitinfo.MoveSpeed = 100.0f;
    build_menu_selectlocation(player, shb_ziggurat);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "-320", "queue" });
    shb_wait_for_construction(shb_ziggurat, NULL, &zig1);
    T_NOT_NULL(zig1);
    if (!zig1) { shb_end(&fx); return; }
    shb_step_frame();

    T_ASSERT(G_IsEntitySelected(player->client, acolyte));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "960", "-320", "queue" });
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(G_UnitQueuedOrderCount(acolyte), 1);

    uint32_t const release_time = G_GetConstruction(zig1)->worker_release_time;
    T_ASSERT(release_time > level.time);
    while (level.time < release_time + FRAMETIME) shb_step_frame();
    T_NULL(G_GetConstruction(zig1)->worker);
    T_EQ(G_UnitQueuedOrderCount(acolyte), 0);
    T_EQ(acolyte->orders->build_project, shb_ziggurat);
    FOR_LOOP(i, 240) {
        shb_step_frame();
        zig2 = shb_find_building(shb_ziggurat, zig1);
        if (zig2) break;
    }
    T_NOT_NULL(zig2);
    shb_end(&fx);
}

/* Unrelated production or building-upgrade completions must not cancel active Shift placement. */
TEST(wc3_shift_build, background_upgrade_and_train_refresh_preserve_active_shift_placement) {
    UnitData_t wd;
    UnitProfile_t wp;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *peasant = shb_spawn_worker(MAKEFOURCC('h', 'p', 'e', 'a'), STR_HUMAN, "hhou", &wd, &wp, -256.0f, 0.0f);
    edict_t *barracks = alloc_test_unit(shb_barracks, 384.0f, -384.0f);
    UnitProfile_t bprof = *barracks->data.UnitProfile;

    bprof.trains = "hfoo";
    barracks->data.UnitProfile = &bprof;
    barracks->s.player = 0;
    barracks->svflags |= SVF_MONSTER;
    barracks->s.flags |= EF_BUILDING;
    gi.LinkEntity(barracks);

    build_menu_selectlocation(player, shb_farm);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_ASSERT(player->client->menu.order_queue_chained);

    G_RefreshBuildingUpgradeUI(0);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(player->client->menu.build_project, shb_farm);
    T_ASSERT(player->client->commands_dirty);

    T_ASSERT(SP_TrainUnit(barracks, MAKEFOURCC('h', 'f', 'o', 'o')));
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(player->client->menu.build_project, shb_farm);

    /* Second Shift click still works after background refreshes, and Escape still cancels. */
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "256", "64", "queue" });
    T_EQ(G_UnitQueuedOrderCount(peasant), 1);
    CMD_CancelCommand(player);
    T_NULL(player->client->menu.on_location_selected);
    T_EQ(player->client->menu.build_project, 0);
    shb_end(&fx);
}

/* An Orc Peon inside a Burrow stays selectable only to a controller, rejects unqueued orders
 * that would yank it out, and executes Shift-queued moves once the Burrow completes. */
TEST(wc3_shift_build, inside_construction_worker_rejects_unqueued_orders_and_enemy_selection) {
    UnitData_t data;
    UnitProfile_t profile;
    shbFixture_t fx = shb_begin();
    edict_t *player = fx.player;
    edict_t *peon = shb_spawn_worker(MAKEFOURCC('o', 'p', 'e', 'o'), STR_ORC, "otrb", &data, &profile, 0.0f, 0.0f);
    edict_t *burrow = NULL;
    vec2_t const dest = { 384.0f, 192.0f };

    build_menu_selectlocation(player, shb_burrow);
    G_ClientCommand(player, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    shb_wait_for_construction(shb_burrow, NULL, &burrow);
    T_NOT_NULL(burrow);
    if (!burrow) { shb_end(&fx); return; }
    shb_step_frame();

    T_ASSERT(G_UnitCanBeSelected(player->client, peon));
    T_ASSERT(!G_UnitCanBeSelected(&game.clients[1], peon));
    T_ASSERT(G_UnitStaysSelected(&game.clients[1], peon)); /* one who had it selected keeps looking at it (#3314) */
    T_ASSERT(!G_IssueUnitBuildOrder(peon, shb_burrow, &dest, false, 0));
    T_ASSERT(!G_IssueUnitPointOrder(peon, "move", &dest, false, 0, 0.0f));
    T_ASSERT(peon->build == burrow);
    T_ASSERT(peon->s.renderfx & RF_HIDDEN);

    T_ASSERT(G_IssueUnitPointOrder(peon, "move", &dest, true, 0, 0.0f));
    T_EQ(G_UnitQueuedOrderCount(peon), 1);
    G_CompleteConstruction(burrow);
    T_EQ(G_UnitQueuedOrderCount(peon), 0);
    T_EQ(G_GetCurrentOrderId(peon), G_OrderId("move"));
    shb_end(&fx);
}
#endif
