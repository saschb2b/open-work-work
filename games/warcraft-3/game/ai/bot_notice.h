#ifndef BOT_NOTICE_H
#define BOT_NOTICE_H

#include "g_local.h"

/* What the items (g_bot_items.c) and the spells (skills/s_ai_notice.c) that a computer's units and creeps use by themselves
 * share: when a unit is free for one, how often a computer aims, and who has come near. */

/* One item or spell that waits for an enemy to come near. */
typedef struct {
    edict_t const *unit; // who has it
    float reach; // world units to an enemy's edge
    uint32_t since; // level.time at which it came to the unit; it looks every half a second from then on
} botWatch_t;

bool G_BotTold(edict_t *unit, edict_t *enemy, edict_t *mate);
bool G_BotMayUse(edict_t *unit);
bool G_BotMayAim(edict_t const *unit, edict_t const *target);
void G_BotAimed(edict_t const *unit, edict_t const *target);
bool G_BotLooks(uint32_t since);
void G_BotWatched(void);
bool G_BotFoeCame(botWatch_t const *watch, edict_t const *foe);
void G_BotNoticeFrame(void);
void G_BotNoticeReset(void);

#endif
