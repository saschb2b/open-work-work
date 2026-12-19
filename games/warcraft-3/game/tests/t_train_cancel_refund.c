#ifdef BZ_TESTS
#include "t_utils.h"

#define REFUND_BARRACKS MAKEFOURCC('h', 'b', 'a', 'r')
#define REFUND_TOWN_HALL MAKEFOURCC('h', 't', 'o', 'w')
#define REFUND_KEEP MAKEFOURCC('h', 'k', 'e', 'e')
#define REFUND_FOOTMAN MAKEFOURCC('h', 'f', 'o', 'o')
#define REFUND_RIFLEMAN MAKEFOURCC('h', 'r', 'i', 'f')

void unit_build(edict_t *self, uint32_t class_id);
bool check_jass(cstring_t func);

static char const cancel_refund_balance[] =
    "ID;PWXL;N;E\nB;X6;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K420\nC;X5;K20\nC;X6;K0\n"
    "C;X1;Y5;K\"hrif\"\nC;X2;K205\nC;X3;K30\nC;X4;K535\nC;X5;K26\nC;X6;K0\n"
    "C;X1;Y6;K\"hbar\"\nC;X4;K1500\nC;X6;K1\nE\n";

static char const cancel_refund_script[] =
    "globals\n"
    "  unit barracks = null\n"
    "  unit hall = null\n"
    "  integer playerTrains = 0\n"
    "  integer unitTrains = 0\n"
    "  integer upgrades = 0\n"
    "  integer playerGold = 0\n"
    "  integer playerLumber = 0\n"
    "  integer unitGold = 0\n"
    "  integer unitLumber = 0\n"
    "  integer upgradeGold = 0\n"
    "  integer upgradeLumber = 0\n"
    "  boolean retryCancel = false\n"
    "endglobals\n"
    "function TrainCanceled takes nothing returns nothing\n"
    "  if GetTriggerUnit() == barracks and GetTrainedUnitType() == 'hrif' then\n"
    "    set playerTrains = playerTrains + 1\n"
    "    set playerGold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
    "    set playerLumber = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)\n"
    "    if retryCancel then\n"
    "      set retryCancel = false\n"
    "      call BJassAssert(IssueImmediateOrderById(barracks, 851976), \"empty queue takes a second cancel\")\n"
    "      call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, playerGold + 1)\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function UnitTrainCanceled takes nothing returns nothing\n"
    "  if GetTriggerUnit() == barracks and GetTrainedUnitType() == 'hrif' then\n"
    "    set unitTrains = unitTrains + 1\n"
    "    set unitGold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
    "    set unitLumber = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)\n"
    "  endif\n"
    "endfunction\n"
    "function UpgradeCanceled takes nothing returns nothing\n"
    "  if GetTriggerUnit() == hall then\n"
    "    set upgrades = upgrades + 1\n"
    "    set upgradeGold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
    "    set upgradeLumber = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)\n"
    "  endif\n"
    "endfunction\n"
    "function CancelTrain takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrderById(barracks, 851976), \"Rifleman cancellation accepted\")\n"
    "endfunction\n"
    "function CheckTrainRefund takes nothing returns nothing\n"
    "  call BJassAssert(playerTrains == 1 and unitTrains == 1, \"both train-cancel events once\")\n"
    "  call BJassAssert(playerGold == 18770 and playerLumber == 19635, \"player callback before refund\")\n"
    "  call BJassAssert(unitGold == 18770 and unitLumber == 19635, \"unit callback before refund\")\n"
    "endfunction\n"
    "function CancelTrainWithRetry takes nothing returns nothing\n"
    "  set retryCancel = true\n"
    "  call CancelTrain()\n"
    "  call BJassAssert(playerTrains == 2 and unitTrains == 2, \"retry did not cancel the detached entry again\")\n"
    "endfunction\n"
    "function CancelUpgrade takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrderById(hall, 851976), \"Keep cancellation accepted\")\n"
    "  call BJassAssert(upgrades == 1, \"upgrade canceled once\")\n"
    "  call BJassAssert(upgradeGold == 920 and upgradeLumber == 947, \"upgrade callback after refund\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger train = CreateTrigger()\n"
    "  local trigger own = CreateTrigger()\n"
    "  local trigger upgrade = CreateTrigger()\n"
    "  set barracks = CreateUnit(Player(0), 'hbar', 128.0, 100.0, 0.0)\n"
    "  set hall = CreateUnit(Player(0), 'htow', 384.0, 100.0, 0.0)\n"
    "  call TriggerRegisterPlayerUnitEvent(train, Player(0), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)\n"
    "  call TriggerAddAction(train, function TrainCanceled)\n"
    "  call TriggerRegisterUnitEvent(own, barracks, EVENT_UNIT_TRAIN_CANCEL)\n"
    "  call TriggerAddAction(own, function UnitTrainCanceled)\n"
    /* The fixture common.j omits EVENT_PLAYER_UNIT_UPGRADE_CANCEL. */
    "  call TriggerRegisterPlayerUnitEvent(upgrade, Player(0), ConvertPlayerUnitEvent(30), null)\n"
    "  call TriggerAddAction(upgrade, function UpgradeCanceled)\n"
    "endfunction\n";

TEST(wc3_train_cancel_refund, rifleman_callback_reads_before_refund_and_keep_reads_after) {
    static UnitProfile_t const upgrade_profile = { .upgrade = "hkee" }, barracks_profile = { .trains = "hfoo,hrif" };
    slkTestData_t *rows, *old;
    edict_t *bar = NULL, *hall = NULL;
    gameClient_t *client = &game.clients[0];

    reset_entities(); setup_test_world();
    rows = parse_slk_string(cancel_refund_balance);
    old = G_SetSLKRows("UnitBalance", rows);
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    T_ASSERT(run_test_jass(cancel_refund_script));
    FILTER_EDICTS(unit, unit->inuse) {
        if (unit->class_id == REFUND_BARRACKS) bar = unit;
        if (unit->class_id == REFUND_TOWN_HALL) hall = unit;
    }
    T_NOT_NULL(bar);
    T_NOT_NULL(hall);
    if (bar && hall) {
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
        client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
        hall->data.UnitProfile = &upgrade_profile;
        bar->data.UnitProfile = &barracks_profile; /* who produces nothing refuses the empty cancel (#3096) */
        T_ASSERT(G_StartBuildingUpgrade(hall, REFUND_KEEP));
        T_ASSERT(check_jass("CancelUpgrade"));
        T_ASSERT(!G_BuildingUpgradeActive(hall));
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 920);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 947);

        FOR_LOOP(i, 3) unit_build(bar, REFUND_FOOTMAN);
        unit_build(bar, REFUND_RIFLEMAN);
        T_EQ(G_ProductionQueueCount(bar), 4u);
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 18770;
        client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 19635;
        T_ASSERT(check_jass("CancelTrain"));
        T_EQ(G_ProductionQueueCount(bar), 3u);
        G_RunEvents();
        T_ASSERT(check_jass("CheckTrainRefund"));
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 18975);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 19665);

        G_CancelTrainingQueue(bar, false);
        unit_build(bar, REFUND_RIFLEMAN);
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
        client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
        T_ASSERT(check_jass("CancelTrainWithRetry"));
        T_EQ(G_ProductionQueueCount(bar), 0u);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1206);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1030);
    }
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}
#endif
