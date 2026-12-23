#ifndef BOT_ENEMY_H
#define BOT_ENEMY_H

#include "g_local.h"

/* What a computer's script is told of its enemies (ai/g_bot_enemy.c, #2139). */
bool G_BotIsHostile(player_t *, edict_t *);
bool G_BotIsSeat(edict_t *); // a town hall of any kind, or a Haunted Gold Mine
static inline int32_t G_BotUnitLevel(edict_t const *unit) { return G_UnitIsHero(unit) ? (int32_t)unit->unit_state->hero.level : G_UnitLevel(unit); }
void G_BotStartGetEnemyBase(player_t *);
bool G_BotWaitGetEnemyBase(player_t *);
edict_t *G_BotGetEnemyBase(player_t *);
edict_t *G_BotGetEnemyExpansion(player_t *);
edict_t *G_BotGetMegaTarget(player_t *);
edict_t *G_BotExpansionFoe(player_t *);
bool G_BotIsTowered(edict_t *target);
void G_BotEnemyTick(bot_t *);

/* ai/g_bot_creep_camp.c */
edict_t *G_BotGetCreepCamp(player_t *, int32_t least, int32_t most, bool flyers);

/* ai/g_bot.c */
bool G_BotIsHall(player_t *, edict_t *);

#endif
