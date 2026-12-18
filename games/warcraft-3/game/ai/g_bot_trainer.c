#include "ai/bot_trainer.h"

/* How a finished building of the player's town could train the unit, training or not (BUILD_COMMAND_ABSENT for any
 * other edict): a SetProduce request goes to an AVAILABLE one, and the native's answer depends on whether every
 * one that is AVAILABLE or only lacks the price is busy. */
buildCommandState_t G_BotTrainer(player_t *player, edict_t *ent, uint32_t class_id, int32_t town_id) {
    if (!G_BotUnitAlive(ent) || ent->s.player != PLAYER_NUM(player) || G_GetConstruction(ent) ||
        !G_BotUnitAtTown(player, ent, town_id)) return BUILD_COMMAND_ABSENT;
    return G_GetTrainCommandState(G_GetPlayerClientByNumber(ent->s.player), ent, class_id, NULL, 0);
}

bool G_BotTrainerBusy(edict_t *ent) { return G_UnitHasFlag(ent, UNIT_FLAG_TRAINING) || G_ProductionQueueCount(ent); }

/* A trainer that is becoming another building takes nothing until it is done, so its train command is disabled. One
 * whose unit still lacks a requirement is no trainer yet, upgrading or not. */
static bool G_BotTrainerUpgrading(player_t *player, edict_t *ent, uint32_t class_id, int32_t town_id) {
    char lacks[128];
    return G_BotUnitAlive(ent) && ent->s.player == PLAYER_NUM(player) && G_BuildingUpgradeActive(ent) &&
        G_ProducerCanTrain(ent, class_id) && G_BotUnitAtTown(player, ent, town_id) &&
        !G_UnmetRequirements(G_GetPlayerClientByNumber(ent->s.player), class_id, 0, &(requirementNote_t){ lacks, sizeof(lacks) });
}

/* 1.29.2's SetProduce answers false for a unit whose every producer is training (buildlogq, #1606): common.ai's
 * OneBuildLoop then ends its pass, so each Farm waited for the Peasant before it to start, and the Blacksmith for
 * the fifth Footman of a Barracks that was training and out of food. Fix (#2886): it answers the same for a Peasant
 * asked of a Town Hall that is upgrading to a Keep (tools/parity/probes/upgrading-hall.j). Only those measured
 * cases: a building, a Hero, a unit no producer can train, or an idle producer short of the price keep the accepted
 * answer. */
bool G_BotTrainBusy(player_t *player, uint32_t class_id, int32_t town_id) {
    bool busy = false;
    if (!player || G_UnitIsBuilding(class_id) || G_UnitTypeIsHero(class_id)) return false;
    FILTER_EDICTS(ent, G_BotTrainer(player, ent, class_id, town_id) >= BUILD_COMMAND_UNAFFORDABLE) {
        if (!G_BotTrainerBusy(ent)) return false;
        busy = true;
    }
    FILTER_EDICTS(ent, G_BotTrainerUpgrading(player, ent, class_id, town_id)) return true;
    return busy;
}
