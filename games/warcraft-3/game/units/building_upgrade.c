#include "units/building_upgrade.h"
#include "units/leave_orders.h"
#include "units/production_order.h"

/* The start of a building's upgrade in place: its order's event, the payment, then the upgrade. */

static buildCommandState_t upgrade_state(edict_t *building, uint32_t unit_id, string_t reason, uint32_t size) {
    return G_GetBuildingUpgradeCommandState(&(buildingUpgradeCommandParams_t){
        .client = G_GetPlayerClientByNumber(building->s.player), .producer = building, .unit_id = unit_id,
        .reason = reason, .reason_size = size });
}

static void upgrade_begin(edict_t *building, uint32_t unit_id) {
    gameClient_t *client = G_GetPlayerClientByNumber(building->s.player);
    UnitBalance_t const *target = G_UnitBalance(unit_id);
    int32_t gold, lumber, food;

    G_GetBuildingUpgradeCosts(&(buildingUpgradeCostParams_t){
        .building = building, .unit_id = unit_id, .gold = &gold, .lumber = &lumber, .food = &food });
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] -= gold;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] -= lumber;

    /* Upgrade construction is owned by the existing edict. Reuse the otherwise
     * producer-local research scalars for target/cost/timing state; queued
     * UpgradeData research continues to live on hidden training edicts. */
    G_FreeResearch(building);
    research_t *study = G_AddResearch(building);
    *study = (research_t){ .component = study->component, .upgrade = unit_id, .gold = gold, .lumber = lumber,
                           .duration = (float)MAX(0, target->buildTime), .started = G_Time() };
    G_SetUnitFoodUsed(building, MAX(0, target->foodUsed));
    G_AddPlayerTechInProgress(client, unit_id, 1);
    G_BeginBuildingUpgradeLook(building);
    /* A Defend a script gave the building raises its off order first, the ability still there; the type's change at the
     * end takes it and raises the second (units/unit_form.c, morph-abilities2.j). */
    G_PublishLeaveOrders(building);
    G_PublishEvent(building, EVENT_PLAYER_UNIT_UPGRADE_START);
    G_PublishEvent(building, EVENT_UNIT_UPGRADE_START);
}

bool G_TryStartBuildingUpgrade(buildingUpgradeStartParams_t const *params) {
    edict_t *building = params ? params->building : NULL;
    uint32_t unit_id = params ? params->unit_id : 0;
    if (!building || !unit_id) return false;
    gameClient_t *client = G_GetPlayerClientByNumber(building->s.player);
    if (!client || client->ps.number != building->s.player) return false;
    edict_t *clent = G_GetPlayerEntityByNumber(building->s.player);
    char reason[128];
    buildCommandState_t state = upgrade_state(building, unit_id, reason, sizeof(reason));
    if (params->state) *params->state = state;
    if (params->reason && params->reason_size) strlcpy(params->reason, reason, params->reason_size);
    if (state != BUILD_COMMAND_AVAILABLE) {
        if (!params->quiet && clent && client->connected && reason[0]) G_ShowBuildCommandError(clent, state, reason);
        return false;
    }
    G_ClearUnitOrderQueue(building);
    if (building->stand) building->stand(building);
    /* A clicked upgrade is the building's current order as a script's is. */
    if (G_ProductionOrderRuns(building, unit_id, PRODUCE_ORDER) &&
        upgrade_state(building, unit_id, NULL, 0) == BUILD_COMMAND_AVAILABLE) {
        upgrade_begin(building, unit_id);
        if (!params->quiet) G_RefreshBuildingUpgradeUI(building->s.player);
    }
    G_ProductionOrderEnds(building, unit_id);
    return true; /* taken, also when its trigger left nothing to begin */
}

bool G_StartBuildingUpgrade(edict_t *b, uint32_t id) { return G_TryStartBuildingUpgrade(&(buildingUpgradeStartParams_t){ .building = b, .unit_id = id }); }
