#ifndef BOT_TRAINER_H
#define BOT_TRAINER_H

#include "g_local.h"

/* What a SetProduce request for a trained unit may ask of one building (ai/g_bot_trainer.c, used by G_BotProduce). */
buildCommandState_t G_BotTrainer(player_t *player, edict_t *ent, uint32_t class_id, int32_t town_id);
bool G_BotTrainerBusy(edict_t *ent);
bool G_BotUnitAtTown(player_t *player, edict_t *unit, int32_t town_id); // ai/g_bot.c; town -1 is any

#endif
