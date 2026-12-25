#ifndef WC3_SESSION_HOST_TRANSFER_H
#define WC3_SESSION_HOST_TRANSFER_H

#include "g_local.h"

/* Any game but a campaign mission goes back to the screen it was made on, which only the menu knows (menu_main.c;
 * measured, #844). */
#define GAME_ENDED_MENU "menu_game_ended"

/* A network game that goes on at another player's machine when its host leaves or is lost
 * (session/g_host_transfer.c, docs/architecture/host-migration.md). */
void G_RequestLeaveGame(cstring_t menu);
bool G_CanHost(edict_t *ent);
void G_HostTransfer(hostTransferEvent_t event, uint32_t player, uint32_t value);

/* WriteGame without the flush to disk (session/g_save.c). */
bool G_CopyGame(cstring_t filename);

/* Forgets the difficulty that a level change staged for its next map (core/g_main.c): leaving goes to no map. */
void G_ResetDifficultyTransition(void);

#endif
