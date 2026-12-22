#ifndef PLAYER_ALLY_PLANS_H
#define PLAYER_ALLY_PLANS_H

/* Ally Plans: a player who turned it on sees its allies' pointers, what each is about to order and what each has selected
 * (player/g_ally_plans.c, docs/games/warcraft-3/ally-plans.md). A machine is named by its view's selection bit
 * (G_ClientViewBit), so two that share a player have a plan each. Nothing here is saved. */

#include "g_local.h"

/* The Options row's choice, cl_ally_plans: what the player sees of its allies, whatever they chose for themselves. */
typedef enum {
    ALLY_PLANS_OFF,
    ALLY_PLANS_CURSORS, /* pointers, armed commands and structures to be built */
    ALLY_PLANS_ALL,     /* and selections */
} allyPlans_t;

void G_SetAllyPlans(edict_t *clent, int32_t choice);          /* "userinfo cl_ally_plans <choice>" */
void G_PlanPointer(edict_t const *clent, inputCmd_t const *cmd); /* BZ_INPUT_POINTER */
void G_PlanCommand(edict_t const *clent, ability_t const *ability); /* about to run; it may open a target mode */
void G_PlanArea(edict_t const *clent, int32_t image, float radius); /* what the player's own pointer now carries */
void G_PlanCursor(gameClient_t *client);                      /* the view's own pointer was written */
void G_RunAllyPlans(bool paused);                             /* each tick, a paused game's too */
uint32_t G_WriteAllyPlans(edict_t const *clent, uint8_t *data, uint32_t size); /* BZ_GAME_DATAGRAM_PEERS, 0 for none */
void G_ForgetPlan(uint32_t view_bit);                         /* that machine left its player */
void G_ResetAllyPlans(void);

#endif
