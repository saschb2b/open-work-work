#ifdef BZ_TESTS

/* The AI native SetProduce upgrades a finished building in place when the requested id is one a building lists
 * under Upgrade (Keep, Guard Tower): no worker's Builds names those, so they used to be refused all game. */

#include "../g_local.h"
#include "../ai/bot_trainer.h"
#include "../units/upgrade_progress.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    UPG_HALL = MAKEFOURCC('h','t','o','w'),
    UPG_KEEP = MAKEFOURCC('h','k','e','e'),
    UPG_WATCH = MAKEFOURCC('h','w','t','w'),
    UPG_GUARD = MAKEFOURCC('h','g','t','w'),
    UPG_CANNON = MAKEFOURCC('h','c','t','w'),
    UPG_PEASANT = MAKEFOURCC('h','p','e','a'),
    UPG_PLAYER = 2, // player slot; the bot fixtures' usual computer player
};

/* Costs are not the stock ones, so the charged difference proves the player's own upgrade path paid. */
static const char upg_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y7;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K400\nC;X3;K200\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K730\nC;X3;K410\nC;X4;K2000\nC;X5;K140\nC;X6;K1\n"
    "C;X1;Y4;K\"hwtw\"\nC;X2;K30\nC;X3;K20\nC;X4;K300\nC;X5;K25\nC;X6;K1\n"
    "C;X1;Y5;K\"hgtw\"\nC;X2;K100\nC;X3;K70\nC;X4;K500\nC;X5;K40\nC;X6;K1\n"
    "C;X1;Y6;K\"hctw\"\nC;X2;K200\nC;X3;K120\nC;X4;K600\nC;X5;K40\nC;X6;K1\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K75\nC;X4;K220\nC;X5;K15\nE\n";
static const char upg_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"hwtw\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y5;K\"hgtw\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y6;K\"hctw\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* 1.29.2's HumanUnitFunc.txt: the hall and the tower list their upgrades, the Peasant builds neither target. */
static const char upg_profile_slk[] =
    "ID;PWXL;N;E\nB;X3;Y7;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\nC;X3;K\"Upgrade\"\n"
    "C;X1;Y2;K\"htow\"\nC;X3;K\"hkee\"\n"
    "C;X1;Y3;K\"hkee\"\n"
    "C;X1;Y4;K\"hwtw\"\nC;X3;K\"hgtw,hctw\"\n"
    "C;X1;Y5;K\"hgtw\"\nC;X1;Y6;K\"hctw\"\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K\"htow,hwtw\"\nE\n";

/* The swapped-in unit tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
} upgRows_t;

/* A hall row of its own: the fixture schema has no classification column, and TownHall is what makes an AI town. */
static UnitBalance_t upg_hall_balance;

static upgRows_t upg_install(void) {
    upgRows_t rows = { parse_slk_string(upg_balance_slk), parse_slk_string(upg_ui_slk), parse_slk_string(upg_profile_slk) };
    gameClient_t *client = &game.clients[UPG_PLAYER];
    reset_entities();
    setup_test_world();
    rows.old_balance = G_SetSLKRows("UnitBalance", rows.balance);
    rows.old_ui = G_SetSLKRows("UnitUI", rows.ui);
    rows.old_profile = G_SetProfileRows(rows.profile);
    upg_hall_balance = *G_UnitBalance(UPG_HALL);
    upg_hall_balance.type = "TownHall";
    client->ps.number = UPG_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    return rows;
}

static void upg_restore(upgRows_t rows) {
    reset_entities();
    G_SetProfileRows(rows.old_profile);
    G_SetSLKRows("UnitUI", rows.old_ui);
    G_SetSLKRows("UnitBalance", rows.old_balance);
    free_slk_rows(rows.profile);
    free_slk_rows(rows.ui);
    free_slk_rows(rows.balance);
}

static edict_t *upg_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    if (class_id == UPG_HALL) unit->data.UnitBalance = &upg_hall_balance;
    return unit;
}

static uint32_t upg_target(edict_t const *building) {
    return G_BuildingUpgradeActive(building) ? G_GetResearch(building)->upgrade : 0;
}

/* The script asks through the native, as human.ai's SetBuildUnit(1, KEEP) and SetBuildUnit(n, GUARD_TOWER) do. */
TEST(wc3_bot_building_upgrade, set_produce_upgrades_a_finished_hall_and_tower_in_place) {
    upgRows_t rows = upg_install();
    player_t *player = &game.clients[UPG_PLAYER].ps;
    edict_t *hall = upg_unit(UPG_HALL, 0, UPG_PLAYER), *tower = upg_unit(UPG_WATCH, 256, UPG_PLAYER);
    edict_t *peasant = upg_unit(UPG_PEASANT, 128, UPG_PLAYER);

    T_ASSERT(G_BotStart(player, "test_building_upgrade.ai", BOT_MELEE));
    G_BotRunFrame();
    T_NOT_NULL(level.bots[UPG_PLAYER].vm);
    if (level.bots[UPG_PLAYER].vm) T_ASSERT(!jass_rterror_pending(level.bots[UPG_PLAYER].vm));
    T_EQ(upg_target(hall), UPG_KEEP);
    T_EQ(upg_target(tower), UPG_GUARD);
    T_EQ(hall->class_id, UPG_HALL);
    T_EQ(peasant->orders->build_project, 0);
    /* Keep 730/410 over Town Hall 400/200, Guard Tower 100/70 over Watch Tower 30/20: each paid once. */
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 330 - 70);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_LUMBER], 5000 - 210 - 50);
    T_EQ(G_GetPlayerTechInProgress(&game.clients[UPG_PLAYER], UPG_KEEP), 1);
    G_BotStop(UPG_PLAYER);
    upg_restore(rows);
}

/* The town argument picks the hall as it picks a barracks for training, and qty is how many may start at once
 * (common.ai's UpgradeAll asks for one per finished hall). */
TEST(wc3_bot_building_upgrade, upgrades_at_the_requested_town_and_up_to_the_quantity) {
    upgRows_t rows = upg_install();
    player_t *player = &game.clients[UPG_PLAYER].ps;
    edict_t *first = upg_unit(UPG_HALL, 0, UPG_PLAYER), *second = upg_unit(UPG_HALL, 4000, UPG_PLAYER);
    edict_t *third = upg_unit(UPG_HALL, 8000, UPG_PLAYER);

    T_EQ(G_BotTown(player, 1), second);
    T_ASSERT(G_BotProduce(player, 1, UPG_KEEP, 1));
    T_EQ(upg_target(first), 0);
    T_EQ(upg_target(second), UPG_KEEP);
    T_EQ(upg_target(third), 0);
    T_ASSERT(!G_BotProduce(player, 1, UPG_KEEP, 1));
    T_ASSERT(G_BotProduce(player, 2, UPG_KEEP, -1));
    T_EQ(upg_target(first), UPG_KEEP);
    T_EQ(upg_target(third), UPG_KEEP);
    T_ASSERT(!G_BotProduce(player, 1, UPG_KEEP, -1));
    upg_restore(rows);
}

/* The player's own command state decides: an unfinished, foreign or unaffordable hall is left alone. */
TEST(wc3_bot_building_upgrade, refuses_unfinished_foreign_and_unaffordable_buildings) {
    upgRows_t rows = upg_install();
    player_t *player = &game.clients[UPG_PLAYER].ps;
    edict_t *site = upg_unit(UPG_HALL, 0, UPG_PLAYER), *foreign = upg_unit(UPG_HALL, 512, 1);
    edict_t *hall;

    G_AddConstruction(site);
    T_ASSERT(!G_BotProduce(player, 1, UPG_KEEP, -1));
    T_EQ(upg_target(site), 0);
    T_EQ(upg_target(foreign), 0);
    hall = upg_unit(UPG_HALL, 1024, UPG_PLAYER);
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 329;
    T_ASSERT(!G_BotProduce(player, 1, UPG_KEEP, -1));
    T_EQ(upg_target(hall), 0);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 329);
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 330;
    T_ASSERT(G_BotProduce(player, 1, UPG_KEEP, -1));
    T_EQ(upg_target(hall), UPG_KEEP);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 0);
    upg_restore(rows);
}

/* Footman Frenzy's clans count the hall they are upgrading into (GetUnitCount('h00M') == 1) and ask for its first
 * research in the same pass (#2886). 1.29.2 takes no research and no trainee from an upgrading hall, whoever asks,
 * and SetProduce answers false while it is the unit's only trainer (tools/parity/probes/upgrading-hall.j). */
TEST(wc3_bot_building_upgrade, upgrading_hall_refuses_research_and_training_until_it_is_done) {
    upgRows_t rows = upg_install();
    player_t *player = &game.clients[UPG_PLAYER].ps;
    edict_t *hall = upg_unit(UPG_HALL, 0, UPG_PLAYER);
    UnitProfile_t profile = { .upgrade = "hkee", .trains = "hpea", .researches = "Rhme" };
    uint32_t const forged = MAKEFOURCC('R','h','m','e');

    hall->data.UnitProfile = &profile;
    T_ASSERT(G_BotStart(player, "test_upgrading_hall.ai", BOT_MELEE));
    G_BotRunFrame();
    T_NOT_NULL(level.bots[UPG_PLAYER].vm);
    if (level.bots[UPG_PLAYER].vm) T_ASSERT(!jass_rterror_pending(level.bots[UPG_PLAYER].vm));
    T_EQ(upg_target(hall), UPG_KEEP);
    T_ASSERT(!G_IssueImmediateOrderById(hall, forged));
    T_ASSERT(!G_IssueImmediateOrderById(hall, UPG_PEASANT));
    T_EQ(G_ProductionQueueCount(hall), 0);
    T_EQ(G_GetPlayerTechInProgress(&game.clients[UPG_PLAYER], forged), 0);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 330); // only the Keep was paid for

    T_ASSERT(G_CompleteBuildingUpgrade(hall));
    hall->data.UnitProfile = &profile;
    T_ASSERT(G_BotUpgrade(player, forged));
    T_EQ(G_ProductionQueueCount(hall), 1);
    G_BotStop(UPG_PLAYER);
    upg_restore(rows);
}

/* An idle hall serves the request while the other one upgrades, and it waits while one trainer is idle. */
TEST(wc3_bot_building_upgrade, idle_hall_serves_requests_while_another_upgrades) {
    upgRows_t rows = upg_install();
    player_t *player = &game.clients[UPG_PLAYER].ps;
    edict_t *first = upg_unit(UPG_HALL, 0, UPG_PLAYER), *second = upg_unit(UPG_HALL, 4000, UPG_PLAYER);
    UnitProfile_t profile = { .upgrade = "hkee", .trains = "hpea", .researches = "Rhme" };

    first->data.UnitProfile = second->data.UnitProfile = &profile;
    T_ASSERT(G_StartBuildingUpgrade(first, UPG_KEEP));
    T_ASSERT(G_BotRequestWaits(player, UPG_PEASANT, -1));
    T_ASSERT(G_BotUpgrade(player, MAKEFOURCC('R','h','m','e')));
    T_EQ(G_ProductionQueueCount(first), 0);
    T_EQ(G_ProductionQueueCount(second), 1);
    T_ASSERT(!G_BotRequestWaits(player, UPG_PEASANT, -1));
    upg_restore(rows);
}

/* A script's colour ends as the upgrade is ordered; 1.29.2's Keep and Castle were plain from then on (tint-morph.j,
 * #2989). A colour set during the upgrade shows. */
TEST(wc3_bot_building_upgrade, an_upgrade_ends_a_scripts_colour) {
    upgRows_t rows = upg_install();
    edict_t *hall = upg_unit(UPG_HALL, 0, UPG_PLAYER);

    hall->vertex_color = MAKE(color32_t, 200, 100, 50, 64);
    G_SetUnitFlag(hall, UNIT_FLAG_VERTEX_COLOR_SET | UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET, true);
    T_ASSERT(G_StartBuildingUpgrade(hall, UPG_KEEP));
    T_ASSERT(!G_UnitHasFlag(hall, UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET));
    T_EQ(hall->vertex_color.a, 255); T_EQ(hall->vertex_color.b, 255);
    hall->vertex_color = MAKE(color32_t, 10, 20, 30, 64);
    G_SetUnitFlag(hall, UNIT_FLAG_VERTEX_COLOR_SET | UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET, true);
    G_RunEntity(hall);
    T_EQ(hall->vertex_color.r, 10); T_EQ(hall->vertex_color.a, 64);
    upg_restore(rows);
}

/* 1.29.2 refuses a Lumber Mill's research while a Peasant still builds it; only training was refused before. */
TEST(wc3_building, scripted_research_waits_for_construction) {
    upgRows_t rows = upg_install();
    edict_t *mill = upg_unit(UPG_WATCH, 0, UPG_PLAYER);
    UnitProfile_t profile = { .researches = "Rhme" };
    uint32_t const forged = MAKEFOURCC('R','h','m','e');

    mill->data.UnitProfile = &profile;
    G_AddConstruction(mill);
    T_ASSERT(!G_IssueImmediateOrderById(mill, forged));
    T_EQ(G_ProductionQueueCount(mill), 0);
    G_FreeConstruction(mill);
    T_ASSERT(G_IssueImmediateOrderById(mill, forged));
    T_EQ(G_ProductionQueueCount(mill), 1);
    upg_restore(rows);
}

#endif
