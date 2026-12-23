#ifndef HUD_MINE_WORKERS_H
#define HUD_MINE_WORKERS_H

/* The Gold Mine Workers labels (hud/hud_mine_workers.c, docs/games/warcraft-3/economy-and-unit-presentation.md). */
#include "g_local.h"

void G_UpdateMineWorkerLabels(void);          /* each frame */
void G_ResendMineWorkerLabels(void);          /* a client begins */
void G_SetMineWorkers(edict_t *ent, bool on); /* "userinfo cl_mine_workers <0|1>" */

#endif
