/*
 * cl_update.h — the game's own updates (client/cl_update.c, docs/updates.md): the start's look and the main menu's
 * view of it, and the two steps common/main.c takes: a staged release put in place before anything is loaded, and
 * the start again after the player's Restart now.
 */
#ifndef cl_update_h
#define cl_update_h

#include "client/menu.h"
#include "common/update.h"

void CL_UpdateInit(void);
void CL_UpdateShutdown(void);
void CL_UpdateStatus(menuUpdate_t *out);
void CL_UpdateStartup(string_t *argv);
void CL_UpdateRelaunchIfAsked(void);

#endif
